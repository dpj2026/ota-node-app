#include "main.h"
#include "app/dbg.h"
#include "app/param.h"

/*
 * 参数区布局
 *
 * 位置：Sector 2，起始 0x08008000，共 16KB。
 * 为什么不放 Sector 0/1：那里是 Bootloader 自己，擦了就跑不起来了。
 * 为什么不放 Slot 后面：靠前放方便以后扩展。
 */
#define PARAM_BASE_ADDR     0x08008000UL
#define PARAM_SECTOR        FLASH_SECTOR_2

/* 一条记录 32 字节，16KB 的扇区能放 512 条 */
#define PARAM_REC_SIZE      32UL
#define PARAM_MAX_RECS      (16UL * 1024UL / PARAM_REC_SIZE)

/*
 * 为什么是"追加式"而不是"每次都擦扇区重写"：
 *
 *   Flash 最小擦除单位是 16KB 扇区，而参数只有 32 字节。
 *   如果每改一次参数就擦一次扇区：
 *     - 一次擦除要 1~2 秒
 *     - Flash 擦写寿命只有 1 万次左右，很快耗光
 *     - 擦除期间断电，参数全丢
 *
 *   追加式：往后写一条新的，旧的不动。读取时取 seq 最大的那条。
 *     - 擦除频率降低 512 倍（写满整个扇区才擦一次）
 *     - 断电安全：写一半断电，那条记录的 magic 不完整，
 *       读的时候自动跳过，退回上一条有效记录
 */

/* ============================================================
 * 参数区读取：扫全扇区，找 seq 最大的那条有效记录
 * ============================================================ */
int param_read(param_rec_t *out)
{
  /* 这一行是整个 Flash 操作最重要的技巧，拆开看：
       PARAM_BASE_ADDR        → 0x08008000，一个整数
       (const param_rec_t *)  → 把它转成"指向 param_rec_t 的指针"
       const                  → 表示"我只读，不写"，是给编译器的承诺
     转换之后，base 就变成了一个"数组的首地址"，
     下面可以像普通数组一样用 base[0]、base[1]…
     每次 base[i] 会自动跳过 i * sizeof(param_rec_t) = i * 32 字节。
     
     ★ 这就是 Flash 地址能直接当数组用的原因：
       Flash 是内存映射的，读它和读 RAM 没区别。 */
  const param_rec_t *base = (const param_rec_t *)PARAM_BASE_ADDR;

  uint32_t i;
  uint32_t best_seq = 0;      /* 目前见过的最大序号 */
  int      best_idx = -1;     /* 最大序号那条记录在哪个下标 */

  for (i = 0; i < PARAM_MAX_RECS; i++)
  {
    /* 魔数不对 → 这条是空的（0xFFFFFFFF）或写坏的，跳过 */
    if (base[i].magic != PARAM_MAGIC)
    {
      continue;
    }

    /* 是有效记录。如果比之前见过的更新（seq 更大），就记住它。
       注意用 >= 还是 > ：用 > 的话，seq 相同时保留先找到的；
       用 >= 保留后找到的。这里用 > 更符合"第一次遇到最大"的直觉，
       实际上 seq 不会重复，所以区别不大。 */
    if ((best_idx < 0) || (base[i].seq > best_seq))
    {
      best_seq = base[i].seq;
      best_idx = (int)i;
      /* 把整条记录拷出来。C 语言里结构体可以直接赋值，
         编译器会自动逐字节拷贝（32 字节）。 */
      *out = base[i];
    }
  }

  return best_idx;
}

/* ============================================================
 * 参数区写入：找到第一个空位，把记录写进去
 * ============================================================ */
int param_write(const param_rec_t *rec)
{
  const param_rec_t     *base = (const param_rec_t *)PARAM_BASE_ADDR;
  uint32_t               i;
  uint32_t               valid_cnt = 0;
  uint32_t               write_idx = PARAM_MAX_RECS;
  HAL_StatusTypeDef      st;
  uint32_t               sector_error = 0xFFFFFFFFUL;
  FLASH_EraseInitTypeDef erase;

  /* ---------- 第 1 步：统计现有有效记录 ---------- */

  /* 为什么要先数一遍？
     因为"有没有有效记录"决定了扇区该不该擦：
       - 一条都没有 → 扇区可能是脏的（不是全 FF），必须擦
       - 有记录     → 扇区是干净的，往后追加就行，不用擦 */
  for (i = 0; i < PARAM_MAX_RECS; i++)
  {
    if (base[i].magic == PARAM_MAGIC)
    {
      valid_cnt++;
    }
  }

  /* ---------- 第 2 步：决定写到哪个位置 ---------- */

  if (valid_cnt == 0)
  {
    /* 空扇区（或脏数据）。把 write_idx 设成越界值，
       让它走下面的擦除分支。这一步是关键：
       Flash 只能 1→0，如果目标位置不是 0xFF，
       写入会变成"按位与"，数据全变样且 HAL 不报错。 */
    uart_printf("[param] no valid rec, will erase sector\r\n");
    write_idx = PARAM_MAX_RECS;
  }
  else
  {
    /* 已有记录，找第一个空位（magic 不是魔数的位置） */
    for (i = 0; i < PARAM_MAX_RECS; i++)
    {
      if (base[i].magic != PARAM_MAGIC)
      {
        write_idx = i;
        break;
      }
    }
  }

  /* ---------- 第 3 步：需要时擦除整个扇区 ---------- */

  if (write_idx >= PARAM_MAX_RECS)
  {
    uart_printf("[param] erasing sector 2 ...\r\n");

    HAL_FLASH_Unlock();

    erase.TypeErase    = FLASH_TYPEERASE_SECTORS;
    erase.Sector       = PARAM_SECTOR;
    erase.NbSectors    = 1;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;

    st = HAL_FLASHEx_Erase(&erase, &sector_error);
    HAL_FLASH_Lock();

    if (st != HAL_OK)
    {
      uart_printf("[param] sector erase FAILED st=%d sector_err=0x%08lX\r\n",
                  (int)st, (unsigned long)sector_error);
      return -1;
    }

    write_idx = 0;
  }

  /* ---------- 第 4 步：写入 8 个 32 位字 ---------- */

  {
    const uint32_t *words = (const uint32_t *)rec;

    HAL_FLASH_Unlock();

    for (i = 0; i < (PARAM_REC_SIZE / 4UL); i++)
    {
      st = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD,
                             PARAM_BASE_ADDR + write_idx * PARAM_REC_SIZE + i * 4UL,
                             (uint64_t)words[i]);
      if (st != HAL_OK)
      {
        uart_printf("[param] write word[%lu] FAILED st=%d\r\n",
                    (unsigned long)i, (int)st);
        HAL_FLASH_Lock();
        return -1;
      }
    }

    HAL_FLASH_Lock();
  }


  return (int)write_idx;
}

/* ============================================================
 * 自测：读现状 → 写一条 → 再读，验证读到的就是刚写的
 * ============================================================ */
void param_test(void)
{
  param_rec_t r;
  param_rec_t w;
  int         idx;
  int         new_idx;

  uart_printf("\r\n[param] ---- test start ----\r\n");

  /* ---------- 读 ---------- */
  idx = param_read(&r);
  if (idx < 0)
  {
    uart_printf("[param] no valid record (fresh sector)\r\n");
    /* 没有旧记录，就从 seq=1 开始 */
    w.seq = 1;
  }
  else
  {
    uart_printf("[param] found at #%d: seq=%lu slot=%lu ver=0x%08lX len=%lu\r\n",
                idx,
                (unsigned long)r.seq,
                (unsigned long)r.slot,
                (unsigned long)r.version,
                (unsigned long)r.len);
    /* 有新记录，序号在前一条基础上 +1 */
    w.seq = r.seq + 1;
  }

  /* ---------- 组织一条新记录 ---------- */
  w.magic   = PARAM_MAGIC;
  w.slot    = 0;            /* 从 Slot 0 启动 */
  w.version = 0x00010000UL; /* v1.0.0 */
  w.len     = 0x2E38UL;     /* 你 App 的实际大小，看 map 文件的 Size */
  w.crc     = 0;            /* 2.3 阶段填真值 */
  w.boot_ok = BOOT_CONFIRMED;   /* 自测记录：当作已确认 */
  w.retry   = 0;

  /* ---------- 写 ---------- */
  new_idx = param_write(&w);
  if (new_idx < 0)
  {
    uart_printf("[param] write FAILED\r\n");
    return;
  }

  uart_printf("[param] written at #%d, seq=%lu\r\n",
              new_idx, (unsigned long)w.seq);

  /* ---------- 再读，验证读回来的就是刚写的 ---------- */
  idx = param_read(&r);
  if (idx < 0)
  {
    uart_printf("[param] re-read: nothing?! BUG\r\n");
    return;
  }

  uart_printf("[param] re-read at #%d: seq=%lu slot=%lu ver=0x%08lX\r\n",
              idx,
              (unsigned long)r.seq,
              (unsigned long)r.slot,
              (unsigned long)r.version);

  /* 逐步比对，确认字段没错位。
     如果这里 MISMATCH，通常说明结构体大小不是 32 字节，
     可以用 uart_printf("%lu", (unsigned long)sizeof(param_rec_t)) 打印确认真实大小。 */
  uart_printf("[param] check seq   : %s\r\n", (r.seq     == w.seq)     ? "OK" : "MISMATCH");
  uart_printf("[param] check slot  : %s\r\n", (r.slot    == w.slot)    ? "OK" : "MISMATCH");
  uart_printf("[param] check ver   : %s\r\n", (r.version == w.version) ? "OK" : "MISMATCH");
  uart_printf("[param] check size  : sizeof = %lu byte\r\n",
              (unsigned long)sizeof(param_rec_t));

  uart_printf("[param] ---- test end ----\r\n");
}

/* ============================================================
 * 以下两个函数给 M3（回滚机制）用
 * ============================================================ */

/*
 * App 报到：把当前记录标成"已确认"
 *
 * 什么时候该调：
 *   App 启动后稳定运行一段时间（比如 10 秒）再调。
 *   为什么不能一启动就调：如果新固件有"启动就崩"的 bug，
 *   一启动就报到等于骗 Bootloader，回滚机制就失效了。
 *
 * 为什么不重复写：如果已经是 BOOT_CONFIRMED 就直接返回，
 *   避免每次上电都往 Flash 写一条记录（参数区寿命有限）。
 */
int param_mark_ok(void)
{
  param_rec_t rec;
  int         idx;
  int         w;

  idx = param_read(&rec);

  if (idx < 0)
  {
    /* 参数区是空的（全新设备）。写一条"已确认"记录作为基线，
       这样 Boot 下次启动知道这版是好的。 */
    rec.magic   = PARAM_MAGIC;
    rec.seq     = 1;
    rec.slot    = 0;
    rec.version = 0;
    rec.len     = 0;
    rec.crc     = 0;
    rec.boot_ok = BOOT_CONFIRMED;
    rec.retry   = 0;

    w = param_write(&rec);
    return (w < 0) ? -1 : 0;
  }

  /* 已经确认过就不用再写，省 Flash 寿命 */
  if (rec.boot_ok == BOOT_CONFIRMED)
  {
    return 0;
  }

  /* 从 PENDING 变成 CONFIRMED，序号递增 */
  rec.seq     = rec.seq + 1U;
  rec.boot_ok = BOOT_CONFIRMED;
  rec.retry   = 0;

  w = param_write(&rec);
  return (w < 0) ? -1 : 0;
}

/*
 * 启动失败计数 +1
 *
 * 什么时候该调：
 *   Bootloader 发现 boot_ok 仍是 BOOT_PENDING（上次启动没报到），
 *   说明"上次那版固件没能正常跑起来"，把它记一次。
 *
 * 返回值：自增后的次数；写失败返回 0xFFFFFFFF
 */
uint32_t param_inc_retry(void)
{
  param_rec_t rec;
  int         idx;
  int         w;

  idx = param_read(&rec);

  if (idx < 0)
  {
    return 0xFFFFFFFFUL;
  }

  rec.seq   = rec.seq + 1U;
  rec.retry = rec.retry + 1U;

  w = param_write(&rec);

  if (w < 0)
  {
    return 0xFFFFFFFFUL;
  }

  return rec.retry;
}
