/**
  ******************************************************************************
  * @file    main.c
  * @brief   实验一 · LED 流水灯（普中-精灵 STM32F103C8T6）
  *
  *   硬件：底板 LED 模块 D1~D8 接 PA0~PA7，低电平点亮
  *         核心板 LED 接 PC13（本实验不用）
  *
  *   现象：8 个 LED 依次点亮，形成流水效果，循环往复，每个约 300ms
  ******************************************************************************
  */

#include "main.h"

static void SystemClock_Config(void);
static void LED_Init(void);
static void LED_Write(uint8_t dat);

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  LED_Init();

  while (1)
  {
    for (uint8_t i = 0; i < 8; i++)
    {
      /* 低电平点亮：把第 i 位清零，其余置 1 */
      LED_Write((uint8_t)~(1U << i));
      HAL_Delay(300);
    }
  }
}

/**
  * @brief 系统时钟：HSE 8MHz × 9 = 72MHz（C8T6 上限）
  */
static void SystemClock_Config(void)
{
  RCC_OscInitTypeDef osc = {0};
  RCC_ClkInitTypeDef clk = {0};

  osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  osc.HSEState = RCC_HSE_ON;
  osc.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  osc.HSIState = RCC_HSI_ON;
  osc.PLL.PLLState = RCC_PLL_ON;
  osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  osc.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&osc) != HAL_OK)
  {
    Error_Handler();
  }

  clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV2;
  clk.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief PA0~PA7 推挽输出，初始全高（LED 全灭）
  */
static void LED_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();

  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 |
                           GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7,
                    GPIO_PIN_SET);

  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 |
             GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &gpio);
}

/**
  * @brief 一次写 8 位到 PA0~PA7（低电平点亮）
  */
static void LED_Write(uint8_t dat)
{
  GPIOA->ODR = (uint8_t)dat;
}

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}
