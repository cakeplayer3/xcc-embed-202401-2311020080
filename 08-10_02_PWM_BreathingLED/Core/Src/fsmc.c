/**
  ******************************************************************************
  * @file    fsmc.c
  * @brief   FSMC 总线配置（实验三 · STM32F103 版）
  *
  *          Bank1.NE3 -> 0x6800 0000 : 6 位数码管（74HC573 锁存）
  *          Bank1.NE4 -> 0x6C00 0000 : ILI9341 TFT（RS = FSMC_A6）
  *
  *          STM32F1 与 F4 的 FSMC 引脚位置一致，区别只是：
  *            1) F1 的 GPIO 没有 Alternate 字段，复用是靠 mode=AF_PP + 引脚固定功能；
  *            2) F1 没有 GPIO_SPEED_FREQ_VERY_HIGH，用 HIGH 即可。
  *          Bank 时序仍然直接写寄存器（BCR/BTR/BWTR），两边通用。
  ******************************************************************************
  */

#include "fsmc.h"
#include "main.h"

static void FSMC_GPIO_Config(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();
  __HAL_RCC_FSMC_CLK_ENABLE();

  GPIO_InitStruct.Mode  = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;

  /* FSMC_D0..D3 = PD14, PD15, PD0, PD1 */
  GPIO_InitStruct.Pin = GPIO_PIN_14 | GPIO_PIN_15 | GPIO_PIN_0 | GPIO_PIN_1;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /* FSMC_D13..D15 = PD8, PD9, PD10 ; FSMC_NOE = PD4 ; FSMC_NWE = PD5 */
  GPIO_InitStruct.Pin = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_4 | GPIO_PIN_5;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /* FSMC_D4..D12 = PE7..PE15 */
  GPIO_InitStruct.Pin = GPIO_PIN_7  | GPIO_PIN_8  | GPIO_PIN_9  | GPIO_PIN_10 |
                        GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 |
                        GPIO_PIN_15;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /* FSMC_A6 = PF12 (LCD register/data select) */
  GPIO_InitStruct.Pin = GPIO_PIN_12;
  HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);

  /* FSMC_NE3 = PG10 (数码管片选) ; FSMC_NE4 = PG12 (LCD 片选) */
  GPIO_InitStruct.Pin = GPIO_PIN_10 | GPIO_PIN_12;
  HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);
}

/**
  * @brief  配置 Bank1 的一个 NOR/SRAM 区
  *   BCR  : MBKEN=1, MTYP=00 (SRAM/LCD), MWID=01 (16-bit), WREN=1, EXTMOD=1
  *   BTR  : 读时序 ADDSET=2, DATAST=30
  *   BWTR : 写时序 ADDSET=2, DATAST=30
  */
static void FSMC_Bank_Config(uint32_t btrIndex, uint32_t bwtrIndex)
{
  uint32_t bcr;
  uint32_t btr;

  bcr = (1UL << 0)    /* MBKEN : 使能 bank             */
      | (0UL << 2)    /* MTYP  : 00 = SRAM/LCD        */
      | (1UL << 4)    /* MWID  : 01 = 16 位数据总线   */
      | (1UL << 12)   /* WREN  : 允许写               */
      | (1UL << 14);  /* EXTMOD: 读写用不同时序       */

  btr = (2UL << 0)    /* ADDSET : 地址建立时间        */
      | (30UL << 8);  /* DATAST : 数据建立时间        */

  FSMC_Bank1->BTCR[btrIndex]     = bcr;
  FSMC_Bank1->BTCR[btrIndex + 1] = btr;
  FSMC_Bank1E->BWTR[bwtrIndex]   = btr;
}

void FSMC_Init(void)
{
  FSMC_GPIO_Config();

  /* NE3 : BCR3/BTR3 = BTCR[4]/BTCR[5], BWTR[2]  (数码管) */
  FSMC_Bank_Config(4, 2);

  /* NE4 : BCR4/BTR4 = BTCR[6]/BTCR[7], BWTR[3]  (TFT LCD) */
  FSMC_Bank_Config(6, 3);
}
