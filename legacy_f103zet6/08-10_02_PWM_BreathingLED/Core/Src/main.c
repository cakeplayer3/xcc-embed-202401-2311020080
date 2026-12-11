/**
  ******************************************************************************
  * @file    main.c
  * @brief   实验三 · PWM 呼吸灯（STM32F103ZET6 版本）
  *
  *          三种模式（按 K1 循环切换）：
  *            0 ON     常亮
  *            1 BLINK  1Hz 闪烁
  *            2 BREATH 呼吸（2 秒一个来回）
  *
  *          F103 没有 TIM10，PF6 上也没有定时器通道，
  *          所以用 TIM3 产生 20kHz 中断做软件 PWM（100 级占空比），
  *          等效 200Hz 刷新，肉眼完全看不出闪烁。
  *
  *          TIM6 : 1 ms 系统节拍（按键消抖、模式计时）
  *          TIM3 : 50 us 软 PWM 时基
  *          K1   : PE0 下降沿中断
  *          L7   : PF6 低电平点亮
  *          LCD  : FSMC NE4（ILI9341）
  ******************************************************************************
  */

#include <stdio.h>
#include "main.h"
#include "gpio.h"
#include "fsmc.h"
#include "lcd.h"

TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim6;

#define APP_TIM_PSC        71U          /* 72MHz / 72 = 1MHz -> 1ms 计数 */
#define APP_TIM_ARR        999U

#define PWM_TIM_PSC        71U          /* 1MHz */
#define PWM_TIM_ARR        49U          /* 50us -> 20kHz */
#define PWM_STEPS          100U         /* 100 级占空比 -> 200Hz */

#define KEY_TICKS          20U
#define BLINK_HALF_MS      500U
#define BREATH_MS          5U
#define BREATH_STEP        4
#define PWM_FULL           PWM_STEPS

#define DISP_PERIOD_MS     200U

/* LED 有效电平：实验板 L7 低电平点亮，默认 0 */
#define LED_ACTIVE_HIGH    0

typedef enum
{
  KEY_IDLE = 0,
  KEY_CHECK,
  KEY_HOLD
} key_state_t;

volatile uint32_t g_tick = 0U;
volatile uint8_t  g_key_flag = 0U;
volatile uint8_t  g_pwm_duty = PWM_FULL;

static key_state_t s_key_state = KEY_IDLE;
static uint8_t     s_key_cnt = 0U;
static uint8_t     s_mode = 0U;
static int8_t      s_dir = 1;
static uint16_t    s_ccr = PWM_FULL;
static uint32_t    s_mode_tick = 0U;
static uint32_t    s_breath_tick = 0U;
static uint32_t    s_last_tick = 0U;
static uint32_t    s_disp_tick = 0U;

void SystemClock_Config(void);
static void MX_TIM6_Init(void);
static void MX_TIM3_Init(void);
static uint8_t Key_Take(void);
static void Key_Scan(uint32_t now);
static void Led_Set(uint16_t ccr);
static void Mode_Enter(uint8_t mode, uint32_t now);
static void Mode_Run(uint32_t now);
static void Disp_Static(void);
static void Disp_Update(void);

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_TIM6_Init();
  MX_TIM3_Init();

  FSMC_Init();
  LCD_Init();
  LCD_Clear(LCD_BLACK);
  Disp_Static();

  Mode_Enter(0U, g_tick);
  s_last_tick = g_tick;

  while (1)
  {
    uint32_t now = g_tick;

    if (now != s_last_tick)
    {
      s_last_tick = now;
      Key_Scan(now);
    }

    Mode_Run(now);

    if ((now - s_disp_tick) >= DISP_PERIOD_MS)
    {
      s_disp_tick = now;
      Disp_Update();
    }
  }
}

/**
  * @brief 系统时钟：HSE 8MHz × 9 = 72MHz（F103 的上限）
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                              | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

static void MX_TIM6_Init(void)
{
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  htim6.Instance = TIM6;
  htim6.Init.Prescaler = APP_TIM_PSC;
  htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim6.Init.Period = APP_TIM_ARR;
  htim6.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    Error_Handler();
  }

  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_TIM_Base_Start_IT(&htim6) != HAL_OK)
  {
    Error_Handler();
  }
}

static void MX_TIM3_Init(void)
{
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = PWM_TIM_PSC;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = PWM_TIM_ARR;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_TIM_Base_Start_IT(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
}

void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    __HAL_RCC_TIM6_CLK_ENABLE();
    HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
  }
  else if (htim->Instance == TIM3)
  {
    __HAL_RCC_TIM3_CLK_ENABLE();
    HAL_NVIC_SetPriority(TIM3_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(TIM3_IRQn);
  }
}

static void Led_Set(uint16_t ccr)
{
  if (ccr > PWM_FULL)
  {
    ccr = PWM_FULL;
  }
  s_ccr = ccr;
  g_pwm_duty = (uint8_t)ccr;
}

static void Mode_Enter(uint8_t mode, uint32_t now)
{
  s_mode = mode % 3U;
  s_mode_tick = now;
  s_breath_tick = now;
  s_dir = 1;

  if (s_mode == 0U)
  {
    Led_Set(PWM_FULL);
  }
  else if (s_mode == 1U)
  {
    Led_Set(PWM_FULL);
  }
  else
  {
    Led_Set(0U);
  }
}

static void Mode_Run(uint32_t now)
{
  int32_t next;

  if (s_mode == 1U)
  {
    if ((now - s_mode_tick) >= BLINK_HALF_MS)
    {
      s_mode_tick = now;
      Led_Set((s_ccr == PWM_FULL) ? 0U : PWM_FULL);
    }
  }
  else if (s_mode == 2U)
  {
    if ((now - s_breath_tick) >= BREATH_MS)
    {
      s_breath_tick = now;
      next = (int32_t)s_ccr + (int32_t)s_dir * BREATH_STEP;
      if (next >= (int32_t)PWM_FULL)
      {
        next = (int32_t)PWM_FULL;
        s_dir = -1;
      }
      else if (next <= 0)
      {
        next = 0;
        s_dir = 1;
      }
      Led_Set((uint16_t)next);
    }
  }
}

static uint8_t Key_Take(void)
{
  uint32_t primask = __get_PRIMASK();
  uint8_t pending;

  __disable_irq();
  pending = g_key_flag;
  g_key_flag = 0U;
  __set_PRIMASK(primask);

  return pending;
}

static void Key_Scan(uint32_t now)
{
  GPIO_PinState level = HAL_GPIO_ReadPin(KEY_GPIO_Port, KEY_Pin);

  if (s_key_state == KEY_IDLE)
  {
    if (Key_Take() != 0U)
    {
      s_key_state = KEY_CHECK;
      s_key_cnt = (level == GPIO_PIN_RESET) ? 1U : 0U;
    }
  }
  else if (s_key_state == KEY_CHECK)
  {
    if (level == GPIO_PIN_RESET)
    {
      s_key_cnt++;
      if (s_key_cnt >= KEY_TICKS)
      {
        s_key_state = KEY_HOLD;
        s_key_cnt = 0U;
        Mode_Enter((uint8_t)((s_mode + 1U) % 3U), now);
      }
    }
    else
    {
      s_key_state = KEY_IDLE;
      s_key_cnt = 0U;
    }
  }
  else
  {
    if (level == GPIO_PIN_SET)
    {
      s_key_cnt++;
      if (s_key_cnt >= KEY_TICKS)
      {
        s_key_state = KEY_IDLE;
        s_key_cnt = 0U;
      }
    }
    else
    {
      s_key_cnt = 0U;
    }
  }
}

static void Disp_Static(void)
{
  LCD_ShowString(8,   8, "PWM BREATHING LED", LCD_CYAN,  LCD_BLACK, 2);
  LCD_ShowString(8,  44, "MODE:", LCD_WHITE, LCD_BLACK, 1);
  LCD_ShowString(8,  66, "CCR1:", LCD_WHITE, LCD_BLACK, 1);
  LCD_ShowString(8,  88, "DUTY:", LCD_WHITE, LCD_BLACK, 1);
  LCD_ShowString(8, 112, "T_BLINK : 1.0 s", LCD_YELLOW, LCD_BLACK, 1);
  LCD_ShowString(8, 134, "T_BREATH: 2.0 s", LCD_YELLOW, LCD_BLACK, 1);
  LCD_ShowString(8, 168, "K1: ON -> BLINK -> BREATH", LCD_GRAY, LCD_BLACK, 1);
  LCD_ShowString(8, 190, "F103: PF6 soft PWM", LCD_GRAY, LCD_BLACK, 1);
}

static void Disp_Update(void)
{
  char buf[16];
  uint16_t duty = (uint16_t)((uint32_t)s_ccr * 100U / PWM_FULL);
  const char *name = (s_mode == 0U) ? "ON    "
                   : (s_mode == 1U) ? "BLINK " : "BREATH";

  LCD_ShowString(64, 44, name, (s_mode == 0U) ? LCD_WHITE : LCD_GREEN, LCD_BLACK, 1);
  sprintf(buf, "%3u/100", (unsigned)s_ccr);
  LCD_ShowString(64, 66, buf, LCD_WHITE, LCD_BLACK, 1);
  sprintf(buf, "%3u%%   ", (unsigned)duty);
  LCD_ShowString(64, 88, buf, LCD_WHITE, LCD_BLACK, 1);
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    g_tick++;
  }
  else if (htim->Instance == TIM3)
  {
    /* 软件 PWM：20kHz 中断，100 级 -> 200Hz 刷新 */
    static uint8_t cnt = 0;
    uint8_t duty = g_pwm_duty;

    cnt++;
    if (cnt >= PWM_STEPS)
    {
      cnt = 0;
    }

    if (cnt == 0U)
    {
      if (duty == 0U)
      {
        /* 全灭 */
        if (LED_ACTIVE_HIGH) { GPIOF->BRR = LED_Pin; } else { GPIOF->BSRR = LED_Pin; }
      }
      else
      {
        /* 点亮 */
        if (LED_ACTIVE_HIGH) { GPIOF->BSRR = LED_Pin; } else { GPIOF->BRR = LED_Pin; }
      }
    }
    else if (cnt == duty)
    {
      /* 关断 */
      if (LED_ACTIVE_HIGH) { GPIOF->BRR = LED_Pin; } else { GPIOF->BSRR = LED_Pin; }
    }
  }
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == KEY_Pin)
  {
    g_key_flag = 1U;
  }
}

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}
