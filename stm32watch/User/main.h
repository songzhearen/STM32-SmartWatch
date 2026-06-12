#ifndef __MAIN_H
#define __MAIN_H

#include "stm32f10x.h"
#include "hal_compat.h"

/* Sampling time for Kalman filter (in seconds) */
#define SAMPLING_TIME ((htim2.Init.Period+1)/((float)1e6))

void Error_Handler(void);

/* Pin definitions */
#define MAX_EN_Pin        GPIO_Pin_13
#define MAX_EN_GPIO_Port  GPIOC

/* NOTE: USB_DET on PF6 is removed — PF6 does not exist on STM32F103C8 */

#define KEY1_Pin          GPIO_Pin_15
#define KEY1_GPIO_Port    GPIOA
#define KEY2_Pin          GPIO_Pin_3
#define KEY2_GPIO_Port    GPIOB
#define KEY3_Pin          GPIO_Pin_4
#define KEY3_GPIO_Port    GPIOB
#define KEY4_Pin          GPIO_Pin_5
#define KEY4_GPIO_Port    GPIOB

#define MPU_INT_Pin       GPIO_Pin_8
#define MPU_INT_GPIO_Port GPIOB
#define MAX_INT_Pin       GPIO_Pin_9
#define MAX_INT_GPIO_Port GPIOB

#endif
