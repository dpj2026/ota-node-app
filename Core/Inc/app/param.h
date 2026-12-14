#ifndef APP_PARAM_H
#define APP_PARAM_H

#include <stdint.h>

/*
 * 参数区：存在 Flash 里的一小块"配置数据"
 *
 * 存的是"下次该从哪个槽启动"+ 固件元信息 + 启动确认状态。
 * 设计成"追加式日志"，不是每次都擦写整扇区 —— 见 param.c 顶部说明。
 */

/* 魔数。"OTA2" 的 ASCII 码：0x4F 0x54 0x41 0x32。
 *
 * 为什么从 "OTA1"(0x4F544131) 改成 "OTA2"：
 *   M3 把原来的保留字段 rsv0/rsv1 启用为 boot_ok/retry。
 *   旧记录里这两个字段都是 0，而 0 在新语义下表示"新固件尚未报到"，
 *   直接兼容会导致旧设备一升级就误判为启动失败、触发回滚。
 *   改掉魔数让所有旧记录作废，读不到记录就走默认路径（slot0），干净。
 *
 * 代价：丢掉这一版之前的参数历史。对开发阶段无所谓。
 */
#define PARAM_MAGIC         0x4F544132UL

/* boot_ok 字段的取值 */
#define BOOT_PENDING        0UL   /* 新固件已写入，但还没确认能正常运行 */
#define BOOT_CONFIRMED      1UL   /* App 启动后报到，确认这版能跑 */

/*
 * 一条记录固定 32 字节（8 个 uint32_t）。
 * 全部用 uint32_t 是刻意的：保证 4 字节对齐、结构体没有填充字节，
 * 这样结构体在内存里的布局和在 Flash 里读出来的完全一致。
 */
typedef struct
{
  uint32_t magic;      /* 魔数，必须等于 PARAM_MAGIC 才算有效记录 */
  uint32_t seq;        /* 序号，从 1 递增，越大越新 */
  uint32_t slot;       /* 1 = 有升级待应用；0 = 正常启动 */
  uint32_t version;    /* 固件版本号，例如 0x00010000 表示 v1.0 */
  uint32_t len;        /* 固件长度（字节） */
  uint32_t crc;        /* 固件 CRC32 */
  uint32_t boot_ok;    /* BOOT_PENDING / BOOT_CONFIRMED —— 新固件是否已报到 */
  uint32_t retry;      /* 连续启动失败次数。达到上限就回滚到 Slot2 */
} param_rec_t;

/* 读最新一条有效记录。
   返回：记录在扇区里的下标（0~511）；没有有效记录返回 -1 */
int param_read(param_rec_t *out);

/* 追加写一条记录（seq 由调用者填好）。
   返回：写入位置下标；失败返回 -1 */
int param_write(const param_rec_t *rec);

/*
 * App 报到：把当前记录标成 BOOT_CONFIRMED，并把 retry 清零。
 *
 * 调用时机：App 启动后稳定运行若干秒再调。
 * 目的：让 Bootloader 知道"这版固件是好的"，下次上电不用再重试/回滚。
 *
 * 返回：0 = 成功（或本来就已确认）；-1 = 失败
 */
int param_mark_ok(void);

/*
 * 启动失败计数 +1。
 * 由 Bootloader 在"发现 boot_ok 仍是 PENDING"时调用。
 * 返回：自增后的次数；失败返回 0xFFFFFFFF
 */
uint32_t param_inc_retry(void);

/* 自测：读→写→再读，验证读写一致。正式产品里不该在启动时调 */
void param_test(void);

#endif /* APP_PARAM_H */
