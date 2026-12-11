/**
  * @brief 8 位共阴数码管（普中-精灵）
  *        段选 a~dp = PA0~PA7（高电平点亮，74HC245 驱动）
  *        位选 = PB3/PB4/PB5 -> 74HC138，Y0~Y7 低有效
  */
#include "seg.h"

/* 共阴段码 0~9（a 在最低位） */
static const uint8_t kSeg[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};

static uint8_t s_buf[8] = {0, 0, 0xFF, 0, 0xFF, 0, 0xFF, 0};   /* 每位的段码；0xFF = 熄灭 */
static uint8_t s_pos = 0;

void SEG_Init(void)
{
  GPIO_InitTypeDef g = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_AFIO_CLK_ENABLE();
  __HAL_AFIO_REMAP_SWJ_NOJTAG();      /* 释放 PB3/PB4 */

  g.Pin = 0x00FF;                     /* PA0~PA7 段选 */
  g.Mode = GPIO_MODE_OUTPUT_PP;
  g.Pull = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &g);

  g.Pin = GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5;   /* PB3~PB5 位选 */
  HAL_GPIO_Init(GPIOB, &g);

  GPIOA->ODR &= 0xFF00;               /* 全灭 */
  GPIOB->BSRR = (GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5);
}

/**
  * @brief 写入 HH-MM-SS（8 位：H H - M M - S S）
  */
void SEG_SetTime(uint8_t hh, uint8_t mm, uint8_t ss)
{
  s_buf[0] = kSeg[hh / 10];
  s_buf[1] = kSeg[hh % 10];
  s_buf[2] = 0x40;                    /* 减号 */
  s_buf[3] = kSeg[mm / 10];
  s_buf[4] = kSeg[mm % 10];
  s_buf[5] = 0x40;
  s_buf[6] = kSeg[ss / 10];
  s_buf[7] = kSeg[ss % 10];
}

/**
  * @brief 每 1ms 扫描一位：先灭 -> 选位 -> 送段码
  */
void SEG_ScanStep(void)
{
  uint8_t pos = s_pos;
  uint8_t sel = pos & 0x07;

  GPIOB->BSRR = (GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5);   /* 位选全高 = 全灭 */
  GPIOA->ODR = (GPIOA->ODR & 0xFF00) | 0x00;              /* 段码清零 */

  /* 74HC138: C=B5, B=B4, A=B3 */
  if (sel & 0x01) { GPIOB->BRR  = GPIO_PIN_3; } else { GPIOB->BSRR = GPIO_PIN_3; }
  if (sel & 0x02) { GPIOB->BRR  = GPIO_PIN_4; } else { GPIOB->BSRR = GPIO_PIN_4; }
  if (sel & 0x04) { GPIOB->BRR  = GPIO_PIN_5; } else { GPIOB->BSRR = GPIO_PIN_5; }

  GPIOA->ODR = (GPIOA->ODR & 0xFF00) | s_buf[pos];

  s_pos = (uint8_t)((s_pos + 1) & 0x07);
}
