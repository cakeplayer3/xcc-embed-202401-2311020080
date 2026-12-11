/**
  ******************************************************************************
  * @file    stm32f1xx_hal_msp.c
  * @brief   外设底层初始化（MSP）：USART1 / TIM6 / TIM7（STM32F103 版）
  ******************************************************************************
  */

#include "main.h"

void HAL_MspInit(void)
{
  __HAL_RCC_AFIO_CLK_ENABLE();
  __HAL_RCC_PWR_CLK_ENABLE();
  /* F103: 关闭 JTAG、保留 SWD，释放 PB3/PB4/PA15 */
  __HAL_AFIO_REMAP_SWJ_NOJTAG();
  HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
}

/**
  * @brief  USART1：PA9 = TX，PA10 = RX，115200-8-N-1
  */
void HAL_UART_MspInit(UART_HandleTypeDef *uartHandle)
{
  GPIO_InitTypeDef gpio = {0};

  if (uartHandle->Instance != USART1)
  {
    return;
  }

  __HAL_RCC_USART1_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  gpio.Pin   = GPIO_PIN_9;                 /* TX : 复用推挽 */
  gpio.Mode  = GPIO_MODE_AF_PP;
  gpio.Pull  = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &gpio);

  gpio.Pin  = GPIO_PIN_10;                 /* RX : 浮空输入 */
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &gpio);

  HAL_NVIC_SetPriority(USART1_IRQn, 1, 1);
  HAL_NVIC_EnableIRQ(USART1_IRQn);
}

void HAL_UART_MspDeInit(UART_HandleTypeDef *uartHandle)
{
  if (uartHandle->Instance != USART1)
  {
    return;
  }
  __HAL_RCC_USART1_CLK_DISABLE();
  HAL_GPIO_DeInit(GPIOA, GPIO_PIN_9 | GPIO_PIN_10);
  HAL_NVIC_DisableIRQ(USART1_IRQn);
}

/**
  * @brief  TIM6（1 s 软件时钟）/ TIM7（1 ms 数码管扫描）：只开时钟 + NVIC
  */
void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *timBase)
{
  if (timBase->Instance == TIM6)
  {
    __HAL_RCC_TIM6_CLK_ENABLE();
    HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 3U, 0U);
    HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
  }
  else if (timBase->Instance == TIM7)
  {
    __HAL_RCC_TIM7_CLK_ENABLE();
    HAL_NVIC_SetPriority(TIM7_IRQn, 3U, 0U);
    HAL_NVIC_EnableIRQ(TIM7_IRQn);
  }
}
