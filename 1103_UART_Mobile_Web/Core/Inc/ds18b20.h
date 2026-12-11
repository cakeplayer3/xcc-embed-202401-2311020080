/**
  * @brief DS18B20 单总线驱动（PA11，普中-精灵）
  */
#ifndef __DS18B20_H
#define __DS18B20_H

#include "main.h"

void DS18B20_Init(void);
uint8_t DS18B20_Start(void);
int16_t DS18B20_ReadTemp(void);   /* 返回 摄氏度×10，例如 253 表示 25.3℃ */

#endif
