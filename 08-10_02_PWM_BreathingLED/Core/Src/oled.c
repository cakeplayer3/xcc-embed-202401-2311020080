/**
  ******************************************************************************
  * @file    oled.c
  * @brief   SSD1306 128x64 OLED 驱动（软件 I2C，SCL=PB6，SDA=PB7）
  *          字形取自 public domain 的 font8x8_basic.h
  ******************************************************************************
  */
#include "oled.h"
#include "font8x8_basic.h"

#define OLED_SCL_PIN   GPIO_PIN_6
#define OLED_SDA_PIN   GPIO_PIN_7
#define OLED_PORT      GPIOB
#define OLED_ADDR      0x78      /* 0x3C << 1 */

/* ---------- 软件 I2C ---------- */
static void i2c_delay(void) { for (volatile uint8_t i = 0; i < 8; i++) { } }

static void scl(uint8_t v) { HAL_GPIO_WritePin(OLED_PORT, OLED_SCL_PIN, v ? GPIO_PIN_SET : GPIO_PIN_RESET); }
static void sda(uint8_t v) { HAL_GPIO_WritePin(OLED_PORT, OLED_SDA_PIN, v ? GPIO_PIN_SET : GPIO_PIN_RESET); }

static void i2c_start(void)
{
  sda(1); i2c_delay(); scl(1); i2c_delay();
  sda(0); i2c_delay(); scl(0); i2c_delay();
}

static void i2c_stop(void)
{
  sda(0); i2c_delay(); scl(1); i2c_delay();
  sda(1); i2c_delay();
}

static void i2c_write_byte(uint8_t b)
{
  for (uint8_t i = 0; i < 8; i++)
  {
    sda((b & 0x80) ? 1 : 0);
    b <<= 1;
    i2c_delay();
    scl(1); i2c_delay();
    scl(0); i2c_delay();
  }
  sda(1); i2c_delay();          /* 释放 SDA，忽略 ACK */
  scl(1); i2c_delay();
  scl(0); i2c_delay();
}

/* ---------- SSD1306 ---------- */
static void oled_write_cmd(uint8_t cmd)
{
  i2c_start();
  i2c_write_byte(OLED_ADDR);
  i2c_write_byte(0x00);         /* 命令 */
  i2c_write_byte(cmd);
  i2c_stop();
}

static void oled_write_data(uint8_t dat)
{
  i2c_start();
  i2c_write_byte(OLED_ADDR);
  i2c_write_byte(0x40);         /* 数据 */
  i2c_write_byte(dat);
  i2c_stop();
}

static void oled_set_pos(uint8_t page, uint8_t col)
{
  oled_write_cmd((uint8_t)(0xB0 | (page & 0x07)));
  oled_write_cmd((uint8_t)(0x00 | (col & 0x0F)));
  oled_write_cmd((uint8_t)(0x10 | ((col >> 4) & 0x0F)));
}

void OLED_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOB_CLK_ENABLE();

  gpio.Pin = OLED_SCL_PIN | OLED_SDA_PIN;
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(OLED_PORT, &gpio);

  scl(1); sda(1);
  HAL_Delay(100);

  oled_write_cmd(0xAE);           /* off */
  oled_write_cmd(0xD5); oled_write_cmd(0x80);
  oled_write_cmd(0xA8); oled_write_cmd(0x3F);
  oled_write_cmd(0xD3); oled_write_cmd(0x00);
  oled_write_cmd(0x40);
  oled_write_cmd(0x8D); oled_write_cmd(0x14);   /* charge pump */
  oled_write_cmd(0x20); oled_write_cmd(0x00);
  oled_write_cmd(0xA1);
  oled_write_cmd(0xC8);
  oled_write_cmd(0xDA); oled_write_cmd(0x12);
  oled_write_cmd(0x81); oled_write_cmd(0xCF);
  oled_write_cmd(0xD9); oled_write_cmd(0xF1);
  oled_write_cmd(0xDB); oled_write_cmd(0x40);
  oled_write_cmd(0xA4);
  oled_write_cmd(0xA6);
  oled_write_cmd(0xAF);

  OLED_Clear();
}

void OLED_Clear(void)
{
  for (uint8_t page = 0; page < 8; page++)
  {
    oled_set_pos(page, 0);
    for (uint8_t col = 0; col < 128; col++)
    {
      oled_write_data(0x00);
    }
  }
}

/**
  * @brief 在 (x,y) 显示一个字符，size = 1(8x8) / 2(16x16)
  */
void OLED_ShowChar(uint8_t x, uint8_t y, char ch, uint8_t size)
{
  uint8_t idx = (uint8_t)ch;
  if (idx < 32 || idx > 126) { idx = ' '; }

  if (size == 1)
  {
    oled_set_pos(y, x);
    for (uint8_t i = 0; i < 8; i++)
    {
      oled_write_data((uint8_t)font8x8_basic[idx][i]);
    }
  }
  else
  {
    for (uint8_t page = 0; page < 2; page++)
    {
      oled_set_pos((uint8_t)(y + page), x);
      for (uint8_t i = 0; i < 8; i++)
      {
        uint8_t b = (uint8_t)font8x8_basic[idx][i];
        uint8_t out = 0;
        for (uint8_t bit = 0; bit < 8; bit++)
        {
          if (b & (1U << bit)) { out |= (uint8_t)(0x03U << (bit * 2)); }
        }
        oled_write_data(out);   /* 每个点横向放大 2 倍，占 16 列 */
      }
    }
  }
}

void OLED_ShowString(uint8_t x, uint8_t y, const char *str, uint8_t size)
{
  while (*str)
  {
    OLED_ShowChar(x, y, *str, size);
    x = (uint8_t)(x + (size == 1 ? 8 : 8));   /* 8x8 字体，1 字符 8 列 */
    str++;
  }
}

void OLED_ShowNum(uint8_t x, uint8_t y, uint16_t num, uint8_t len, uint8_t size)
{
  char buf[6];
  for (int8_t i = (int8_t)(len - 1); i >= 0; i--)
  {
    buf[i] = (char)('0' + num % 10);
    num /= 10;
  }
  for (uint8_t i = 0; i < len; i++)
  {
    OLED_ShowChar((uint8_t)(x + i * 8), y, buf[i], size);
  }
}
