/**
  ******************************************************************************
  * @file    oled.h
  * @brief   SSD1306 OLED（软件 I2C，PB6/PB7）
  ******************************************************************************
  */
#ifndef __OLED_H
#define __OLED_H

#include "main.h"

void OLED_Init(void);
void OLED_Clear(void);
void OLED_ShowChar(uint8_t x, uint8_t y, char ch, uint8_t size);
void OLED_ShowString(uint8_t x, uint8_t y, const char *str, uint8_t size);
void OLED_ShowNum(uint8_t x, uint8_t y, uint16_t num, uint8_t len, uint8_t size);

#endif /* __OLED_H */
