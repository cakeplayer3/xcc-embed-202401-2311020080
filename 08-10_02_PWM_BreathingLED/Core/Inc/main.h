/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : 实验三（PWM 呼吸灯）— STM32F103ZET6 版本
  *
  *                  硬件映射（沿用实验板的丝印，与 F407 版本一致）：
  *                    K1  -> PE0   上拉，下降沿中断
  *                    L7  -> PF6   低电平点亮
  *
  *                  与 F407 版的差异：
  *                    F103 没有 TIM10，PF6 也没有定时器通道，
  *                    所以用 TIM3 产生 20kHz 中断做**软件 PWM** 驱动 PF6，
  *                    呼吸效果与硬件 PWM 一致，且不用改板子接线。
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

void Error_Handler(void);

/* Private defines -----------------------------------------------------------*/
#define KEY_Pin             GPIO_PIN_0
#define KEY_GPIO_Port       GPIOE

#define LED_Pin             GPIO_PIN_6
#define LED_GPIO_Port       GPIOF

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
