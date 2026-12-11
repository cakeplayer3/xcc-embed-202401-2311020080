/**
  ******************************************************************************
  * @file    main.c
  * @brief   实验四 · 串口上报 + 上位机网页监测（普中-精灵 STM32F103C8T6）
  *
  *   硬件：
  *     USART1 : PA9(TX) / PA10(RX) —— 板载 CH340，115200-8-N-1
  *     DS18B20: PA11
  *     数码管 : 段选 PA0~PA7，位选 PB3/PB4/PB5（74HC138）
  *     按键   : K1 = PA15（时+1），K2 = PA12（分+1）
  *
  *   协议（ASCII，换行分隔）：
  *     上位机 -> 板卡 : YY MM DD W HH MM SS（7 字节二进制日期包）
  *     板卡 -> 上位机 : ACK,<序号>,<时>,<分>,<秒>
  *     板卡 -> 上位机 : ENV,<温度 0.1℃>,<秒>
  ******************************************************************************
  */
#include <stdio.h>
#include <string.h>
#include "main.h"
#include "ds18b20.h"
#include "seg.h"

UART_HandleTypeDef huart1;
TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim4;

#define RING_LEN   128

static volatile uint8_t  s_ring[RING_LEN];
static volatile uint16_t s_head, s_tail;
static uint8_t  s_rx_byte;

static volatile uint8_t  s_tick1s;
static volatile uint8_t  s_key_k1, s_key_k2;

static uint8_t  s_hh = 9, s_mm = 41, s_ss = 30;
static uint8_t  s_ack_seq;
static uint16_t s_env_cnt;
static int16_t  s_temp;
static uint32_t s_last_env;

static void SystemClock_Config(void);
static void USART1_Init(void);
static void TIM_Init(void);
static void KEY_Init(void);
static void Line_Send(const char *s);
static void Date_Parse(const uint8_t *f);

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  SEG_Init();
  SEG_SetTime(s_hh, s_mm, s_ss);
  DS18B20_Init();
  USART1_Init();
  TIM_Init();
  KEY_Init();

  Line_Send("HELLO,STM32F103C8T6,LAB4");
  DS18B20_Start();

  while (1)
  {
    /* ---- 串口收包：7 字节定长 ---- */
    uint8_t  frame[7];
    uint8_t  n = 0;
    while (n < 7 && s_tail != s_head)
    {
      frame[n++] = s_ring[s_tail];
      s_tail = (uint16_t)((s_tail + 1) % RING_LEN);
    }
    if (n == 7)
    {
      uint8_t ok = (frame[1] >= 1 && frame[1] <= 12) &&
                   (frame[2] >= 1 && frame[2] <= 31) &&
                   (frame[4] < 24) && (frame[5] < 60) && (frame[6] < 60);
      if (ok) { Date_Parse(frame); }
    }

    /* ---- 1 秒节拍 ---- */
    if (s_tick1s)
    {
      s_tick1s = 0;
      if (++s_ss >= 60) { s_ss = 0; if (++s_mm >= 60) { s_mm = 0; if (++s_hh >= 24) { s_hh = 0; } } }
      SEG_SetTime(s_hh, s_mm, s_ss);
    }

    /* ---- 按键 ---- */
    if (s_key_k1) { s_key_k1 = 0; s_hh = (uint8_t)((s_hh + 1) % 24); SEG_SetTime(s_hh, s_mm, s_ss); }
    if (s_key_k2) { s_key_k2 = 0; s_mm = (uint8_t)((s_mm + 1) % 60); SEG_SetTime(s_hh, s_mm, s_ss); }

    /* ---- 每 2 秒上报一次温度 ---- */
    if (HAL_GetTick() - s_last_env >= 2000)
    {
      char buf[40];
      s_last_env = HAL_GetTick();
      s_temp = DS18B20_ReadTemp();
      DS18B20_Start();
      sprintf(buf, "ENV,%d,%u", (int)s_temp, (unsigned)s_env_cnt++);
      Line_Send(buf);
    }
  }
}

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
  if (HAL_RCC_OscConfig(&osc) != HAL_OK) { Error_Handler(); }

  clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV2;
  clk.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) { Error_Handler(); }
}

static void USART1_Init(void)
{
  GPIO_InitTypeDef g = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_USART1_CLK_ENABLE();

  g.Pin = GPIO_PIN_9;  g.Mode = GPIO_MODE_AF_PP;
  g.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &g);

  g.Pin = GPIO_PIN_10; g.Mode = GPIO_MODE_INPUT; g.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &g);

  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK) { Error_Handler(); }

  HAL_NVIC_SetPriority(USART1_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(USART1_IRQn);
  HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1);
}

static void TIM_Init(void)
{
  __HAL_RCC_TIM2_CLK_ENABLE();
  __HAL_RCC_TIM4_CLK_ENABLE();

  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 7199;
  htim2.Init.Period = 9999;             /* 1 s : TIM2 */
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  HAL_TIM_Base_Init(&htim2);

  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 71;
  htim4.Init.Period = 999;              /* 1 ms : TIM4 */
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  HAL_TIM_Base_Init(&htim4);

  HAL_NVIC_SetPriority(TIM2_IRQn, 3, 0);
  HAL_NVIC_EnableIRQ(TIM2_IRQn);
  HAL_NVIC_SetPriority(TIM4_IRQn, 3, 0);
  HAL_NVIC_EnableIRQ(TIM4_IRQn);

  HAL_TIM_Base_Start_IT(&htim2);
  HAL_TIM_Base_Start_IT(&htim4);
}

static void KEY_Init(void)
{
  GPIO_InitTypeDef g = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_AFIO_CLK_ENABLE();
  __HAL_AFIO_REMAP_SWJ_NOJTAG();        /* 释放 PA15 */

  g.Pin = GPIO_PIN_15 | GPIO_PIN_12;    /* K1=PA15, K2=PA12 */
  g.Mode = GPIO_MODE_IT_FALLING;
  g.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &g);

  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

static void Line_Send(const char *s)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 0xFFFF);
  HAL_UART_Transmit(&huart1, (uint8_t *)"\r\n", 2, 0xFFFF);
}

static void Date_Parse(const uint8_t *f)
{
  char buf[40];
  s_hh = f[4]; s_mm = f[5]; s_ss = f[6];
  SEG_SetTime(s_hh, s_mm, s_ss);
  sprintf(buf, "ACK,%u,%u,%u,%u", (unsigned)s_ack_seq++, s_hh, s_mm, s_ss);
  Line_Send(buf);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    uint16_t next = (uint16_t)((s_head + 1) % RING_LEN);
    if (next != s_tail)
    {
      s_ring[s_head] = s_rx_byte;
      s_head = next;
    }
    HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1);
  }
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2) { s_tick1s = 1; }
  else if (htim->Instance == TIM4) { SEG_ScanStep(); }
}

void HAL_GPIO_EXTI_Callback(uint16_t pin)
{
  if (pin == GPIO_PIN_15) { s_key_k1 = 1; }
  if (pin == GPIO_PIN_12) { s_key_k2 = 1; }
}

void Error_Handler(void)
{
  __disable_irq();
  while (1) { }
}
