/**
  * @brief 8 位共阴数码管动态扫描（段选 PA0~PA7，位选 PB3/PB4/PB5 -> 74HC138）
  */
#ifndef __SEG_H
#define __SEG_H

#include "main.h"

void SEG_Init(void);
void SEG_SetTime(uint8_t hh, uint8_t mm, uint8_t ss);
void SEG_ScanStep(void);      /* 每 1ms 调一次 */

#endif
