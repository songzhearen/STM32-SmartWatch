#include "stm32f10x_it.h"
#include "main.h"
#include "hal_compat.h"
#include "misc.h"

/* External references */
extern volatile uint32_t sys_tick_ms;

/******************************************************************************/
/*            Cortex-M3 Processor Exceptions Handlers                         */
/******************************************************************************/

void NMI_Handler(void)
{
}

void HardFault_Handler(void)
{
    while (1);
}

void MemManage_Handler(void)
{
    while (1);
}

void BusFault_Handler(void)
{
    while (1);
}

void UsageFault_Handler(void)
{
    while (1);
}

void SVC_Handler(void)
{
}

void DebugMon_Handler(void)
{
}

void PendSV_Handler(void)
{
}

/******************************************************************************/
/*                 STM32F10x Peripherals Interrupt Handlers                   */
/******************************************************************************/

/* SysTick: increment millisecond counter */
void SysTick_Handler(void)
{
    sys_tick_ms++;
}

/* TIM2: Kalman filter timer (1ms) + system 250ms software counter */
void TIM2_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM2, TIM_IT_Update) != RESET) {
        TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
        HAL_TIM_PeriodElapsedCallback(&htim2);

        /* Software 250ms system timer: call system callback every 250 Kalman ticks */
        static uint16_t sys_tick_250ms = 0;
        if (++sys_tick_250ms >= 250) {
            sys_tick_250ms = 0;
            HAL_TIM_PeriodElapsedCallback(&htim_sys);
        }
    }
}

/* TIM4: Screen timeout timer (4s) */
void TIM4_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM4, TIM_IT_Update) != RESET) {
        TIM_ClearITPendingBit(TIM4, TIM_IT_Update);
        HAL_TIM_PeriodElapsedCallback(&htim4);
    }
}

/* TIM2 is now the Kalman filter timer (see above) */

/* EXTI3: KEY2 (PB3) */
void EXTI3_IRQHandler(void)
{
    if (EXTI_GetITStatus(EXTI_Line3) != RESET) {
        EXTI_ClearITPendingBit(EXTI_Line3);
        HAL_GPIO_EXTI_Callback(KEY2_Pin);
    }
}

/* EXTI4: KEY3 (PB4) */
void EXTI4_IRQHandler(void)
{
    if (EXTI_GetITStatus(EXTI_Line4) != RESET) {
        EXTI_ClearITPendingBit(EXTI_Line4);
        HAL_GPIO_EXTI_Callback(KEY3_Pin);
    }
}

/* EXTI9_5: KEY4 (PB5), MPU_INT (PB8), MAX_INT (PB9) */
void EXTI9_5_IRQHandler(void)
{
    if (EXTI_GetITStatus(EXTI_Line5) != RESET) {
        EXTI_ClearITPendingBit(EXTI_Line5);
        HAL_GPIO_EXTI_Callback(KEY4_Pin);
    }
    if (EXTI_GetITStatus(EXTI_Line8) != RESET) {
        EXTI_ClearITPendingBit(EXTI_Line8);
        HAL_GPIO_EXTI_Callback(MPU_INT_Pin);
    }
    if (EXTI_GetITStatus(EXTI_Line9) != RESET) {
        EXTI_ClearITPendingBit(EXTI_Line9);
        HAL_GPIO_EXTI_Callback(MAX_INT_Pin);
    }
}

/* EXTI15_10: KEY1 (PA15) */
void EXTI15_10_IRQHandler(void)
{
    if (EXTI_GetITStatus(EXTI_Line15) != RESET) {
        EXTI_ClearITPendingBit(EXTI_Line15);
        HAL_GPIO_EXTI_Callback(KEY1_Pin);
    }
}

/* DMA1 Channel1: ADC complete */
void DMA1_Channel1_IRQHandler(void)
{
    if (DMA_GetITStatus(DMA1_IT_TC1) != RESET) {
        DMA_ClearITPendingBit(DMA1_IT_TC1);
        HAL_ADC_ConvCpltCallback(&hadc);
    }
}

/* DMA1 Channel6: not used — USART2 RX uses circular DMA + main loop polling */

/* USART2: not used — polling handles RX */

/* RTC alarm interrupt */
void RTC_IRQHandler(void)
{
    if (RTC_GetITStatus(RTC_IT_ALR) != RESET) {
        RTC_ClearITPendingBit(RTC_IT_ALR);
        EXTI_ClearITPendingBit(EXTI_Line17);
        HAL_RTC_AlarmAEventCallback(&hrtc);
    }
}
