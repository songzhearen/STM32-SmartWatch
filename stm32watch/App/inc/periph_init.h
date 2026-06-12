#ifndef __PERIPH_INIT_H
#define __PERIPH_INIT_H

#include "stm32f10x.h"
#include "hal_compat.h"

void MX_GPIO_Init(void);
void MX_DMA_Init(void);
void MX_I2C1_Init(void);
void MX_TIM1_Init(void);
void MX_TIM2_Init(void);
void MX_TIM3_Init(void);
void MX_TIM4_Init(void);
void MX_USART1_Init(void);
void MX_USART2_Init(void);
void MX_ADC_Init(void);
void MX_RTC_Init(void);
void Periph_Init(void);

#endif
