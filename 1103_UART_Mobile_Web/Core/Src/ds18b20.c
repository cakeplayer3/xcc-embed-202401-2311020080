/**
  * @brief DS18B20 单总线驱动（PA11）
  *        用 DWT 周期计数器做微秒级延时（72MHz）
  */
#include "ds18b20.h"

#define DQ_PIN    GPIO_PIN_11
#define DQ_PORT   GPIOA

static void dq_out(void)
{
  GPIO_InitTypeDef g = {0};
  g.Pin = DQ_PIN; g.Mode = GPIO_MODE_OUTPUT_OD;
  g.Pull = GPIO_NOPULL; g.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(DQ_PORT, &g);
}

static void dq_in(void)
{
  GPIO_InitTypeDef g = {0};
  g.Pin = DQ_PIN; g.Mode = GPIO_MODE_INPUT; g.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(DQ_PORT, &g);
}

static void delay_us(uint32_t us)
{
  uint32_t start = DWT->CYCCNT;
  uint32_t ticks = us * (SystemCoreClock / 1000000U);
  while ((DWT->CYCCNT - start) < ticks) { }
}

void DS18B20_Init(void)
{
  __HAL_RCC_GPIOA_CLK_ENABLE();
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  dq_out();
  HAL_GPIO_WritePin(DQ_PORT, DQ_PIN, GPIO_PIN_SET);
}

static uint8_t one_wire_reset(void)
{
  uint8_t ack;
  dq_out();
  HAL_GPIO_WritePin(DQ_PORT, DQ_PIN, GPIO_PIN_RESET);
  delay_us(480);
  HAL_GPIO_WritePin(DQ_PORT, DQ_PIN, GPIO_PIN_SET);
  dq_in();
  delay_us(60);
  ack = (HAL_GPIO_ReadPin(DQ_PORT, DQ_PIN) == GPIO_PIN_RESET) ? 1 : 0;
  delay_us(420);
  return ack;
}

static void write_bit(uint8_t b)
{
  dq_out();
  HAL_GPIO_WritePin(DQ_PORT, DQ_PIN, GPIO_PIN_RESET);
  if (b) { delay_us(6); HAL_GPIO_WritePin(DQ_PORT, DQ_PIN, GPIO_PIN_SET); delay_us(64); }
  else   { delay_us(60); HAL_GPIO_WritePin(DQ_PORT, DQ_PIN, GPIO_PIN_SET); delay_us(10); }
}

static uint8_t read_bit(void)
{
  uint8_t b;
  dq_out();
  HAL_GPIO_WritePin(DQ_PORT, DQ_PIN, GPIO_PIN_RESET);
  delay_us(3);
  HAL_GPIO_WritePin(DQ_PORT, DQ_PIN, GPIO_PIN_SET);
  dq_in();
  delay_us(10);
  b = (HAL_GPIO_ReadPin(DQ_PORT, DQ_PIN) == GPIO_PIN_SET) ? 1 : 0;
  delay_us(50);
  return b;
}

static void write_byte(uint8_t b)
{
  for (uint8_t i = 0; i < 8; i++)
  {
    write_bit((uint8_t)(b & 0x01));
    b >>= 1;
  }
}

static uint8_t read_byte(void)
{
  uint8_t b = 0;
  for (uint8_t i = 0; i < 8; i++)
  {
    b >>= 1;
    if (read_bit()) { b |= 0x80; }
  }
  return b;
}

uint8_t DS18B20_Start(void)
{
  if (!one_wire_reset()) { return 0; }
  write_byte(0xCC);     /* skip ROM */
  write_byte(0x44);     /* convert */
  return 1;
}

int16_t DS18B20_ReadTemp(void)
{
  uint8_t tl, th;
  int16_t raw;

  if (!one_wire_reset()) { return -999; }
  write_byte(0xCC);
  write_byte(0xBE);     /* read scratchpad */
  tl = read_byte();
  th = read_byte();

  raw = (int16_t)((th << 8) | tl);
  /* 0.0625℃/LSB -> 返回 0.1℃ 单位 */
  return (int16_t)((raw * 10) / 16);
}
