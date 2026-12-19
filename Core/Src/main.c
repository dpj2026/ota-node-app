/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"
#include "cmsis_os.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <stdarg.h>
#include "app/dbg.h"
#include "app/param.h"
#include "app/oled.h"
#include "app/version.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* 低功耗演示（M6）：
   1 = 不走 RTOS，直接进 STOP 模式（测电流用）
   0 = 正常 FreeRTOS 演示 */
#define LOW_POWER_DEMO   0


/* 测试开关：改成 1 编译出"启动就死"的固件，用于测试回滚机制。
   这种固件 CRC 完全正确（能过 VERIFY、能通过 apply），
   但永远不会调 param_mark_ok() 报到。
   Boot 会认为它没起来 → 重试 3 次 → 自动回滚到旧固件。 */
#define APP_FW_BROKEN   0
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
	/* App 住在 0x08020000，中断向量表要指过去。
     注意：SystemInit() 会把它重置成 0x08000000，所以必须在这里再设一次。
     必须在 HAL_Init() 之前 —— 因为 HAL_Init() 里会启动 SysTick，
     那时向量表还指着 0x08000000 的话，SysTick 中断直接跑飞。 */
  SCB ->VTOR =0x08020000UL;
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART2_UART_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */

#if APP_FW_BROKEN
  /* 模拟"启动就崩"：打印一行然后死循环。
     刻意不调用 param_mark_ok() —— 这正是"新固件失败"的场景。
     注意 CRC 是对的，所以校验拦不住它，必须靠报到+重试机制。 */
  uart_printf("\r\n==== BOOM firmware: hang forever ====\r\n");
  while (1)
  {
  }
#endif
  /* 版本号和 LED 闪码共用 APP_VER_CODE，保证两者永远一致：
     改一个数字，串口打印和闪灯次数同时变。 */
  uart_printf("\r\n====I am APP,VTOR=0x%08lX ====\r\n", (unsigned long)SCB->VTOR);
  uart_printf("APP v1.0.%d  build=%s %s\r\n", APP_VER_CODE, __DATE__, __TIME__);
  uart_printf("LED will blink %d time(s)\r\n", APP_VER_CODE);
  uart_printf("SystemClock = %lu Hz\r\n", (unsigned long)SystemCoreClock);
  uart_printf("PRIMASK = %lu\r\n", (unsigned long)__get_PRIMASK());

  /* ---------- OLED 显示 ----------
     第一行：版本号（跟着 APP_VER_CODE 变）
     第二行：BOOTING... → 10 秒报到后变 CONFIRMED
     演示时肉眼就能看出跑的是哪个版本、有没有报到 */
  OLED_Init();
  OLED_Clear();
  {
    char buf[17];
    snprintf(buf, sizeof(buf), "APP v1.0.%d", APP_VER_CODE);
    OLED_ShowString(1, 1, buf);
  }
  OLED_ShowString(2, 1, "BOOTING...      ");

#if LOW_POWER_DEMO
  /* ============================================================
   * 低功耗演示（M6）：STOP 模式 + KEY0(PE4/EXTI4) 唤醒
   *
   * 循环：
   *   打印 RUN 提示 → 等 3 秒 → 停 TIM6 + OLED 休眠 → 进 STOP
   *   → 按 KEY0 触发 EXTI4 中断 → 醒来 → 重配时钟 → 打印 WOKE UP
   *   → 再进 STOP → ...
   *
   * 为什么唤醒后要重配时钟：
   *   STOP 模式下 PLL 被关闭，唤醒后系统时钟回到 HSI 16MHz。
   *   必须重新 SystemClock_Config() 才回到 168MHz，否则串口会乱码。
   *
   * 为什么进 STOP 前要停 TIM6：
   *   时基 TIM6 每 1ms 中断一次 —— 不停的话 1ms 就把 STOP 叫醒了。
   * ============================================================ */
  __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_4);   /* 清掉可能残留的标志 */

  uart_printf("\r\n===== LOW POWER DEMO (STOP + EXTI4/KEY0) =====\r\n");

  for (;;)
  {
    uart_printf("RUN mode: 3s...\r\n");
    HAL_Delay(3000);
    uart_printf("entering STOP... (press KEY0 to wake)\r\n");
    HAL_Delay(50);

    OLED_WriteCommand(0xAE);     /* OLED 休眠（亮着 10~20mA，比 STOP 大两个数量级） */
    HAL_SuspendTick();           /* 停 TIM6，否则 1ms 后就醒 */

    HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);

    /* ---------- 被 KEY0 唤醒后从这里继续 ---------- */

    SystemClock_Config();        /* STOP 后时钟是 HSI 16MHz，必须重配回 168MHz */
    HAL_ResumeTick();            /* 恢复 HAL 时基 */
    OLED_WriteCommand(0xAF);     /* OLED 亮回来 */

    uart_printf("WOKE UP! SysClk=%lu Hz\r\n", (unsigned long)SystemCoreClock);
  }
#endif
  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();  /* Call init function for freertos objects (in cmsis_os2.c) */
  MX_FREERTOS_Init();

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    /* 原来的报到+闪灯逻辑已经移到 freertos.c 的 StartTask1 里。
       osKernelStart() 不返回，这里永远不会执行到。 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM6 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM6)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
