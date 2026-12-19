/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "app/dbg.h"
#include "app/oled.h"
#include "app/param.h"
#include "app/version.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* ============================================================
 * 优先级反转演示 —— 锁的选择
 *
 * 1 = 互斥锁 osMutex（有优先级继承）
 * 0 = 二值信号量 osSemaphore（无优先级继承）
 *
 * 同一套代码改这个宏重新编译，对比 TaskH 的等待时间：
 *   有继承：H 等锁时，持锁的 L 优先级被临时提升到 H 的级别，
 *           M(17) 抢不动 L -> L 很快干完 -> H 等得短
 *   无继承：M(17) 反复抢占 L(9) -> L 被拖慢 -> H 等得久
 * ============================================================ */
#define DEMO_USE_MUTEX   1

#if DEMO_USE_MUTEX
  #define LOCK_GET()   osMutexAcquire(myMutex01Handle, osWaitForever)
  #define LOCK_PUT()   osMutexRelease(myMutex01Handle)
  #define LOCK_NAME    "MUTEX"
#else
  #define LOCK_GET()   osSemaphoreAcquire(myBinarySem01Handle, osWaitForever)
  #define LOCK_PUT()   osSemaphoreRelease(myBinarySem01Handle)
  #define LOCK_NAME    "SEM"
#endif

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* 空闲循环计数：vApplicationIdleHook 每轮 +1。
   Task02 用它算 CPU 占用（空闲计数越少 = CPU 越忙）。 */
volatile uint32_t g_idle_cnt = 0U;

/* USER CODE END Variables */
/* Definitions for Task1 */
osThreadId_t Task1Handle;
const osThreadAttr_t Task1_attributes = {
  .name = "Task1",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for Taskmonitor */
osThreadId_t TaskmonitorHandle;
const osThreadAttr_t Taskmonitor_attributes = {
  .name = "Taskmonitor",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for TaskL */
osThreadId_t TaskLHandle;
const osThreadAttr_t TaskL_attributes = {
  .name = "TaskL",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow1,
};
/* Definitions for TaskM */
osThreadId_t TaskMHandle;
const osThreadAttr_t TaskM_attributes = {
  .name = "TaskM",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal1,
};
/* Definitions for TaskH */
osThreadId_t TaskHHandle;
const osThreadAttr_t TaskH_attributes = {
  .name = "TaskH",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal1,
};
/* Definitions for myMutex01 */
osMutexId_t myMutex01Handle;
const osMutexAttr_t myMutex01_attributes = {
  .name = "myMutex01"
};
/* Definitions for myBinarySem01 */
osSemaphoreId_t myBinarySem01Handle;
const osSemaphoreAttr_t myBinarySem01_attributes = {
  .name = "myBinarySem01"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

static void busy_loop(uint32_t n);

/* USER CODE END FunctionPrototypes */

void StartTask1(void *argument);
void StartTaskmonitor(void *argument);
void StartaskL(void *argument);
void StartTaskM(void *argument);
void StartTaskH(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */
  /* Create the mutex(es) */
  /* creation of myMutex01 */
  myMutex01Handle = osMutexNew(&myMutex01_attributes);

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* Create the semaphores(s) */
  /* creation of myBinarySem01 */
  myBinarySem01Handle = osSemaphoreNew(1, 1, &myBinarySem01_attributes);

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of Task1 */
  Task1Handle = osThreadNew(StartTask1, NULL, &Task1_attributes);

  /* creation of Taskmonitor */
  TaskmonitorHandle = osThreadNew(StartTaskmonitor, NULL, &Taskmonitor_attributes);

  /* creation of TaskL */
  TaskLHandle = osThreadNew(StartaskL, NULL, &TaskL_attributes);

  /* creation of TaskM */
  TaskMHandle = osThreadNew(StartTaskM, NULL, &TaskM_attributes);

  /* creation of TaskH */
  TaskHHandle = osThreadNew(StartTaskH, NULL, &TaskH_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartTask1 */
/**
  * @brief  Function implementing the Task1 thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartTask1 */
void StartTask1(void *argument)
{
  /* USER CODE BEGIN StartTask1 */
  uint8_t reported = 0U;

  for (;;)
  {
    /* 10 秒后向 Bootloader 报到 —— 确认这版固件能正常跑。
       Boot 收到报到才不会回滚。等 10 秒是为了证明"启动阶段没崩"。 */
    if ((reported == 0U) && (HAL_GetTick() >= 10000U))
    {
      if (param_mark_ok() == 0)
      {
        uart_printf("[app] boot confirmed (10s), no rollback\r\n");
        OLED_ShowString(2, 1, "CONFIRMED       ");
      }
      reported = 1U;
    }

    /* LED2 闪码：闪 APP_VER_CODE 下，然后停顿 */
    for (int i = 0; i < APP_VER_CODE; i++)
    {
      HAL_GPIO_TogglePin(LED2_GPIO_Port, LED2_Pin);
      osDelay(200);
      HAL_GPIO_TogglePin(LED2_GPIO_Port, LED2_Pin);
      osDelay(200);
    }
    osDelay(200);
  }
  /* USER CODE END StartTask1 */
}

/* USER CODE BEGIN Header_StartTaskmonitor */
/**
* @brief Function implementing the Taskmonitor thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskmonitor */
void StartTaskmonitor(void *argument)
{
  /* USER CODE BEGIN StartTaskmonitor */
  uint32_t idle_prev = 0U;
  uint32_t tick_prev = 0U;
  uint32_t idle_rate_max = 0U;   /* 100% 空闲时的"空闲率"（计数/ms） */

  for (;;)
  {
    osDelay(1000);

    uint32_t now  = HAL_GetTick();
    uint32_t idle = g_idle_cnt;
    uint32_t dt   = now - tick_prev;
    uint32_t di   = idle - idle_prev;

    tick_prev = now;
    idle_prev = idle;

    if (dt == 0U) continue;

    /* 用"率"而不是"绝对计数"：第一次的窗口含启动延迟，后续是 1000ms。
       di/dt = 每毫秒的空闲循环次数，与窗口长度无关。 */
    uint32_t rate = di / dt;

    if (idle_rate_max == 0U)
    {
      idle_rate_max = rate;
      uart_printf("[stat] calibrate: idle_rate=%lu per ms\r\n",
                  (unsigned long)idle_rate_max);
    }
    else
    {
      uint32_t idle_x10 = (uint32_t)(((uint64_t)rate * 1000ULL) / idle_rate_max);
      uint32_t busy_x10 = (idle_x10 >= 1000UL) ? 0UL : (1000UL - idle_x10);

      uint32_t t1 = osThreadGetStackSpace(Task1Handle);
      uint32_t t2 = osThreadGetStackSpace(TaskmonitorHandle);

      uart_printf("[stat] CPU=%lu.%lu%%  T1stack=%lu/%luB  T2stack=%lu/%luB\r\n",
                  (unsigned long)(busy_x10 / 10), (unsigned long)(busy_x10 % 10),
                  (unsigned long)t1, 512UL,
                  (unsigned long)t2, 512UL);
    }
  }
  /* USER CODE END StartTaskmonitor */
}

/* USER CODE BEGIN Header_StartaskL */
/**
* @brief Function implementing the TaskL thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartaskL */
void StartaskL(void *argument)
{
  /* USER CODE BEGIN StartaskL */
  for (;;)
  {
    osDelay(100);              /* 启动错开 */

    LOCK_GET();
    busy_loop(5000000UL);     /* 持锁期间"干活"：约 200ms CPU 时间 */
    LOCK_PUT();

    osDelay(500);              /* 空档期：让 H 的下一轮重新对齐到持锁窗口 */
  }
  /* USER CODE END StartaskL */
}

/* USER CODE BEGIN Header_StartTaskM */
/**
* @brief Function implementing the TaskM thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskM */
void StartTaskM(void *argument)
{
  /* USER CODE BEGIN StartTaskM */
  for (;;)
  {
    osDelay(20);
    busy_loop(750000UL);      /* 每 ~50ms 占 CPU 约 30ms。
                                  抢占低优先级的 L（M 17 > L 9）。
                                  本人不碰锁 —— 这正是"反转"的成因。 */
  }
  /* USER CODE END StartTaskM */
}

/* USER CODE BEGIN Header_StartTaskH */
/**
* @brief Function implementing the TaskH thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskH */
void StartTaskH(void *argument)
{
  /* USER CODE BEGIN StartTaskH */
  uint32_t t1;
  uint32_t t2;

  for (;;)
  {
    osDelay(200);              /* 在 L 持锁期间到达 */

    t1 = HAL_GetTick();
    LOCK_GET();                /* 阻塞等锁：这段就是被"反转"的时间 */
    t2 = HAL_GetTick();
    LOCK_PUT();

    uart_printf("[H] wait=%lu ms  [%s]\r\n",
                (unsigned long)(t2 - t1), LOCK_NAME);

    osDelay(600);              /* 空档期，让下一轮重新撞上 L 持锁 */
  }
  /* USER CODE END StartTaskH */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* ============================================================
 * 忙等：占着 CPU 空转 ms 毫秒（不让出 CPU）
 *
 * 为什么必须"忙等"而不是 osDelay：
 *   这个演示模拟"低优先级任务正在干活"。
 *   如果 L 用 osDelay，它会主动让出 CPU —— M 就抢不到它，
 *   优先级反转演示不出来。必须死循环占住 CPU。
 * ============================================================ */
static void busy_loop(uint32_t n)
{
  volatile uint32_t i;

  /* volatile 防止编译器把空循环优化掉。
     每轮循环只消耗 CPU 周期 —— 被 M 抢占时循环暂停，
     所以固定循环次数 = 固定"CPU 时间"。
     这正是优先级反转能测出来的关键。 */
  for (i = 0; i < n; i++)
  {
  }
}
/* ============================================================
 * FreeRTOS 空闲钩子
 *
 * configUSE_IDLE_HOOK = 1 时，空闲任务每循环一次就调一次这个函数。
 * 只做一件极轻的事：计数。
 *
 * 为什么必须极轻：
 *   它每次空闲循环都跑。如果里面做耗时的事，会降低空闲效率，
 *   也影响 CPU 占用的测量精度。
 *
 * 怎么算 CPU 占用：
 *   空闲循环次数越少 → CPU 越忙。
 *   以"空载"时每秒的计数为 100% 基准，反推实际占用。
 * ============================================================ */
void vApplicationIdleHook(void)
{
  g_idle_cnt++;
}
/* USER CODE END Application */

