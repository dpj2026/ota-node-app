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
/* Definitions for Task02 */
osThreadId_t Task02Handle;
const osThreadAttr_t Task02_attributes = {
  .name = "Task02",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartTask1(void *argument);
void StartTask02(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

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

  /* creation of Task02 */
  Task02Handle = osThreadNew(StartTask02, NULL, &Task02_attributes);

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

/* USER CODE BEGIN Header_StartTask02 */
/**
* @brief Function implementing the Task02 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTask02 */
void StartTask02(void *argument)
{
  /* USER CODE BEGIN StartTask02 */
  uint32_t idle_prev = 0U;
  uint32_t tick_prev = 0U;
  uint32_t idle_max  = 0U;   /* 100% 空闲时的每秒计数（标定值） */

  for (;;)
  {
    osDelay(1000);

    uint32_t now  = HAL_GetTick();
    uint32_t idle = g_idle_cnt;
    uint32_t dt   = now - tick_prev;
    uint32_t di   = idle - idle_prev;

    tick_prev = now;
    idle_prev = idle;

    if (idle_max == 0U)
    {
      /* 第一次测量：两个任务此刻都在 osDelay，近似"空载"。
         把这个计数当作 100% 空闲的基准。 */
      idle_max = di;
      uart_printf("[stat] calibrate: idle_max=%lu per %lums\r\n",
                  (unsigned long)idle_max, (unsigned long)dt);
    }
    else
    {
      /* CPU 占用 = 1000 - 空闲比例(千分比)
         用 uint64_t 防溢出：di 可达千万级，di*1000 会超 uint32 */
      uint32_t idle_x10 = (uint32_t)(((uint64_t)di * 1000ULL) / idle_max);
      uint32_t busy_x10 = (idle_x10 >= 1000UL) ? 0UL : (1000UL - idle_x10);

      /* osThreadGetStackSpace 返回"剩余栈字节数"（不是 words） */
      uint32_t t1 = osThreadGetStackSpace(Task1Handle);
      uint32_t t2 = osThreadGetStackSpace(Task02Handle);

      uart_printf("[stat] CPU=%lu.%lu%%  T1stack=%lu/%luB  T2stack=%lu/%luB\r\n",
                  (unsigned long)(busy_x10 / 10), (unsigned long)(busy_x10 % 10),
                  (unsigned long)t1, 512UL,
                  (unsigned long)t2, 512UL);
    }
  }
  /* USER CODE END StartTask02 */
}
/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */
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

