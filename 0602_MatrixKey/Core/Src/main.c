/**
  ******************************************************************************
  * @file    main.c
  * @brief   实验二 · 4×4 矩阵键盘（普中-精灵 STM32F103C8T6）
  *
  *   硬件（教程第 16 章）：
  *     行线：PB8 ~ PB11（输出，逐行拉低）
  *     列线：PB12 ~ PB15（输入，上拉）
  *     LED ：PA0 ~ PA7（低电平点亮），用 8 位显示键值
  *
  *   现象：按下第 r 行第 c 列的键，LED 以二进制显示 4*r+c（0~15）
  ******************************************************************************
  */

#include "main.h"

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void LED_Show(uint8_t value);
static uint8_t Key_Scan(void);

int main(void)
{
  uint8_t key = 0xFF, last = 0xFF;

  HAL_Init();
  SystemClock_Config();
  GPIO_Init();

  while (1)
  {
    key = Key_Scan();
    if (key != 0xFF && key != last)
    {
      LED_Show(key);
      last = key;
    }
    else if (key == 0xFF)
    {
      last = 0xFF;
    }
    HAL_Delay(10);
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

static void GPIO_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /* LED：PA0~PA7 推挽输出，初始全高（全灭） */
  HAL_GPIO_WritePin(GPIOA, 0x00FF, GPIO_PIN_SET);
  gpio.Pin = 0x00FF;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &gpio);

  /* 行线 PB8~PB11：推挽输出，初始高 */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11, GPIO_PIN_SET);
  gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &gpio);

  /* 列线 PB12~PB15：上拉输入 */
  gpio.Pin = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &gpio);
}

/**
  * @brief 逐行拉低扫描，返回 0~15；无键返回 0xFF
  *        加了 20ms 二次确认（消抖）
  */
static uint8_t Key_Scan(void)
{
  for (uint8_t r = 0; r < 4; r++)
  {
    uint16_t row_mask = (uint16_t)(1U << (8 + r));

    /* 先全部拉高，再只拉低当前行 */
    GPIOB->BSRR = (GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11);
    GPIOB->BRR  = row_mask;
    for (volatile uint32_t i = 0; i < 200; i++) { }   /* 等电平稳定 */

    uint16_t col = (uint16_t)((~GPIOB->IDR) >> 12) & 0x0F;
    if (col)
    {
      uint8_t c = 0;
      while (c < 4 && !(col & (1U << c))) { c++; }

      HAL_Delay(20);                                   /* 消抖 */
      col = (uint16_t)((~GPIOB->IDR) >> 12) & 0x0F;
      if (col & (1U << c))
      {
        GPIOB->BSRR = (GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11);
        return (uint8_t)(r * 4 + c);
      }
    }
  }
  GPIOB->BSRR = (GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11);
  return 0xFF;
}

/**
  * @brief 键值以二进制显示在 LED 上（低电平点亮，所以取反）
  */
static void LED_Show(uint8_t value)
{
  GPIOA->ODR = (uint16_t)(~value & 0x00FF);
}

void Error_Handler(void)
{
  __disable_irq();
  while (1) { }
}
