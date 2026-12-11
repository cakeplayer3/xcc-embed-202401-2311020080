/**
  ******************************************************************************
  * @file    main.c
  * @brief   实验三 · PWM 呼吸灯（普中-精灵 STM32F103C8T6）
  *
  *   硬件（教程第 23 章）：
  *     LED D8 : PA7 = TIM3_CH2（硬件 PWM）
  *     按键 K1: PA15（上拉，下降沿中断；需关闭 JTAG 保留 SWD）
  *     OLED   : PB6=SCL，PB7=SDA（软件 I2C）
  *
  *   三模式：ON 常亮 -> BLINK 1Hz 闪烁 -> BREATH 呼吸（2s 一个来回）
  ******************************************************************************
  */
#include <stdio.h>
#include "main.h"
#include "oled.h"

TIM_HandleTypeDef htim3;

#define PWM_PSC        71U      /* 72MHz/72 = 1MHz */
#define PWM_ARR        999U     /* 1MHz/1000 = 1kHz */

static uint8_t  s_mode = 0;
static uint8_t  s_dir = 1;
static uint16_t s_ccr = PWM_ARR + 1;
static uint32_t s_tick = 0;
static uint32_t s_last_blink = 0;
static uint32_t s_last_breath = 0;
static uint32_t s_last_draw = 0;
static volatile uint8_t s_key = 0;

static void SystemClock_Config(void);
static void TIM3_PWM_Init(void);
static void KEY_Init(void);
static void Set_Duty(uint16_t ccr);
static void Draw_Ui(void);

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  /* 关闭 JTAG、保留 SWD，释放 PA15/PB3/PB4 */
  __HAL_RCC_AFIO_CLK_ENABLE();
  __HAL_AFIO_REMAP_SWJ_NOJTAG();

  TIM3_PWM_Init();
  KEY_Init();
  OLED_Init();
  OLED_Clear();
  Draw_Ui();

  Set_Duty(PWM_ARR + 1);      /* 常亮 */

  while (1)
  {
    s_tick = HAL_GetTick();

    if (s_key)
    {
      s_key = 0;
      s_mode = (uint8_t)((s_mode + 1) % 3);
      s_dir = 1;
      if (s_mode == 2) { Set_Duty(0); }
    }

    if (s_mode == 1)          /* BLINK：500ms 翻转 */
    {
      if (s_tick - s_last_blink >= 500)
      {
        s_last_blink = s_tick;
        Set_Duty((s_ccr > PWM_ARR / 2) ? 0 : (PWM_ARR + 1));
      }
    }
    else if (s_mode == 2)     /* BREATH：每 5ms 变 4 */
    {
      if (s_tick - s_last_breath >= 5)
      {
        s_last_breath = s_tick;
        int32_t next = (int32_t)s_ccr + (int32_t)s_dir * 4;
        if (next >= (int32_t)(PWM_ARR + 1)) { next = (int32_t)(PWM_ARR + 1); s_dir = -1; }
        if (next <= 0) { next = 0; s_dir = 1; }
        Set_Duty((uint16_t)next);
      }
    }

    if (s_tick - s_last_draw >= 200)
    {
      s_last_draw = s_tick;
      Draw_Ui();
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

/**
  * @brief PA7 = TIM3_CH2，1kHz PWM
  */
static void TIM3_PWM_Init(void)
{
  GPIO_InitTypeDef gpio = {0};
  TIM_OC_InitTypeDef oc = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_TIM3_CLK_ENABLE();

  gpio.Pin = GPIO_PIN_7;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &gpio);

  htim3.Instance = TIM3;
  htim3.Init.Prescaler = PWM_PSC;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = PWM_ARR;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&htim3) != HAL_OK) { Error_Handler(); }

  oc.OCMode = TIM_OCMODE_PWM1;
  oc.Pulse = PWM_ARR + 1;
  oc.OCPolarity = TIM_OCPOLARITY_HIGH;    /* LED 低电平点亮 -> 占空比高 = 更暗 */
  oc.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &oc, TIM_CHANNEL_2) != HAL_OK) { Error_Handler(); }

  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
}

/**
  * @brief K1 = PA15，上拉输入 + 下降沿中断
  */
static void KEY_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();

  gpio.Pin = GPIO_PIN_15;
  gpio.Mode = GPIO_MODE_IT_FALLING;
  gpio.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &gpio);

  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

/**
  * @brief 设置占空比：ccr = 0 表示最亮，PWM_ARR+1 表示最暗（LED 低电平点亮）
  */
static void Set_Duty(uint16_t ccr)
{
  if (ccr > PWM_ARR + 1) { ccr = PWM_ARR + 1; }
  s_ccr = ccr;
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, PWM_ARR + 1 - ccr);
}

static void Draw_Ui(void)
{
  char buf[20];
  uint16_t bright = (uint16_t)((PWM_ARR + 1 - s_ccr) * 100 / (PWM_ARR + 1));

  OLED_ShowString(0, 0, "PWM BREATHING LED", 1);
  OLED_ShowString(0, 2, "MODE:", 1);
  OLED_ShowString(48, 2, (s_mode == 0) ? "ON    " : (s_mode == 1) ? "BLINK " : "BREATH", 1);

  sprintf(buf, "%3u", (unsigned)bright);
  OLED_ShowString(0, 4, "DUTY:", 1);
  OLED_ShowString(40, 4, buf, 1);
  OLED_ShowString(64, 4, "%", 1);

  OLED_ShowString(0, 6, "K1:MODE  TIM3_CH2", 1);
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == GPIO_PIN_15) { s_key = 1; }
}

void Error_Handler(void)
{
  __disable_irq();
  while (1) { }
}
