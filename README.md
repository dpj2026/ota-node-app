# ota-node-app（应用端）

STM32F407VET6 应用固件，运行在 `0x08020000`，通过 Bootloader 的 OTA 机制升级。

**Bootloader / 协议 / 升级流程** → 见主仓库 `stm32-ota-bootloader`（Boot 端）

---

## 功能

| 功能 | 说明 |
|---|---|
| **OTA 报到** | 启动 10 秒后调 `param_mark_ok()` 确认能跑 —— 不报到的话 Boot 3 次后回滚 |
| **OLED 显示** | SSD1306（软件 I2C，PE2/PE3）：版本号 + 报到状态（BOOTING→CONFIRMED） |
| **LED 闪码** | LED2(PA7) 闪 `APP_VER_CODE` 下 —— 数灯就知道版本 |
| **FreeRTOS** | 5 个任务：报到/闪灯、监控（CPU 占用 / 栈水位）、优先级反转 L/M/H |
| **低功耗** | STOP 模式 + KEY0(PE4/EXTI4) 唤醒，唤醒后重配时钟 |

---

## 关键配置

| 项 | 值 |
|---|---|
| IROM | Start `0x8020000`，Size `0x20000` |
| VTOR | `SCB->VTOR = 0x08020000`（main 的 USER CODE 1） |
| 时基 | **TIM6**（把 SysTick 让给 FreeRTOS） |
| 时钟 | HSE 8MHz → 168MHz |
| 版本号 | `Core/Inc/app/version.h` 的 `APP_VER_CODE` |

### 演示开关（`Core/Src/main.c` 的 USER CODE PD 区）

| 宏 | 默认 | 作用 |
|---|---|---|
| `LOW_POWER_DEMO` | 0 | 1 = 跳过 RTOS 直接进 STOP 模式（低功耗演示）；0 = 正常 RTOS |
| `APP_FW_BROKEN` | 0 | 1 = 编译出"启动就死"的固件（验证 Bootloader 回滚） |

### 优先级反转（`Core/Src/freertos.c`）

| 宏 | 默认 | 实测 |
|---|---|---|
| `DEMO_USE_MUTEX` | 1 | 1 = 互斥锁（优先级继承）→ TaskH 等 ~105ms |
| | | 0 = 二值信号量（无继承）→ TaskH 等 ~240ms |

---

## 任务模型

| 任务 | 优先级 | 职责 |
|---|---|---|
| Task1 | 24 (Normal) | 10 秒报到 + LED 闪码 |
| Taskmonitor | 8 (Low) | 每秒统计 CPU 占用 / 栈水位 |
| TaskL | 9 | 优先级反转演示：持锁忙等 |
| TaskM | 17 | 优先级反转演示：反复占 CPU（不碰锁） |
| TaskH | 25 | 优先级反转演示：等锁并计时 |

---

## 构建

Keil MDK：`MDK-ARM/ota-node.uvprojx` → Rebuild。
After Build 的 `fromelf` 会生成 `ota-node.bin`（OTA 传的二进制）。

**烧录**：
- 首次：Keil F8（ST-Link）
- 之后：用 Bootloader 的 OTA 脚本（`../ota-node/tools/flash-ota.ps1`）

---

## 许可

MIT
