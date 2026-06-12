#ifndef __HAL_COMPAT_H
#define __HAL_COMPAT_H

#include "stm32f10x.h"
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* ========== GPIO Pin Macros ========== */
#define GPIO_PIN_0   GPIO_Pin_0
#define GPIO_PIN_1   GPIO_Pin_1
#define GPIO_PIN_2   GPIO_Pin_2
#define GPIO_PIN_3   GPIO_Pin_3
#define GPIO_PIN_4   GPIO_Pin_4
#define GPIO_PIN_5   GPIO_Pin_5
#define GPIO_PIN_6   GPIO_Pin_6
#define GPIO_PIN_7   GPIO_Pin_7
#define GPIO_PIN_8   GPIO_Pin_8
#define GPIO_PIN_9   GPIO_Pin_9
#define GPIO_PIN_10  GPIO_Pin_10
#define GPIO_PIN_11  GPIO_Pin_11
#define GPIO_PIN_12  GPIO_Pin_12
#define GPIO_PIN_13  GPIO_Pin_13
#define GPIO_PIN_14  GPIO_Pin_14
#define GPIO_PIN_15  GPIO_Pin_15

#define GPIO_PIN_SET   Bit_SET
#define GPIO_PIN_RESET Bit_RESET

/* ========== HAL Status ========== */
#define HAL_OK      0x00
#define HAL_ERROR   0x01
#define HAL_BUSY    0x02
#define HAL_TIMEOUT 0x03

/* ========== Handle Structures ========== */

typedef struct {
    I2C_TypeDef *Instance;
} I2C_HandleTypeDef;

typedef struct {
    USART_TypeDef *Instance;
} UART_HandleTypeDef;

typedef struct {
    struct {
        uint32_t Period;
    } Init;
    TIM_TypeDef *Instance;
} TIM_HandleTypeDef;

typedef struct {
    ADC_TypeDef *Instance;
} ADC_HandleTypeDef;

typedef struct {
    DMA_Channel_TypeDef *Instance;
} DMA_HandleTypeDef;

typedef struct {
    RTC_TypeDef *Instance;
} RTC_HandleTypeDef;

/* ========== RTC Type Definitions ========== */

typedef struct {
    uint8_t Hours;
    uint8_t Minutes;
    uint8_t Seconds;
    uint32_t SubSeconds;
    uint32_t SecondFraction;
    uint32_t DayLightSaving;
    uint32_t StoreOperation;
} RTC_TimeTypeDef;

typedef struct {
    uint8_t WeekDay;
    uint8_t Month;
    uint8_t Date;
    uint8_t Year;
} RTC_DateTypeDef;

typedef struct {
    RTC_TimeTypeDef AlarmTime;
    uint32_t AlarmMask;
    uint32_t AlarmSubSecondMask;
    uint32_t AlarmDateWeekDaySel;
    uint8_t AlarmDateWeekDay;
    uint32_t Alarm;
} RTC_AlarmTypeDef;

/* ========== RTC Constants ========== */
#define RTC_FORMAT_BIN           0x00000000U
#define RTC_FORMAT_BCD           0x00000001U

#define RTC_ALARMMASK_NONE           0x00000000U
#define RTC_ALARMMASK_DATEWEEKDAY    0x80000000U
#define RTC_ALARMMASK_HOURS          0x00800000U
#define RTC_ALARMMASK_MINUTES        0x00008000U
#define RTC_ALARMMASK_SECONDS        0x00000080U

#define RTC_ALARMSUBSECONDMASK_ALL   0x00000000U

#define RTC_ALARMDATEWEEKDAYSEL_DATE    0x00000000U
#define RTC_ALARMDATEWEEKDAYSEL_WEEKDAY 0x40000000U

#define RTC_ALARM_A              0x00000100U

#define RTC_DAYLIGHTSAVING_NONE      0x00000000U
#define RTC_STOREOPERATION_RESET     0x00000000U

#define RTC_WEEKDAY_MONDAY     1U
#define RTC_WEEKDAY_TUESDAY    2U
#define RTC_WEEKDAY_WEDNESDAY  3U
#define RTC_WEEKDAY_THURSDAY   4U
#define RTC_WEEKDAY_FRIDAY     5U
#define RTC_WEEKDAY_SATURDAY   6U
#define RTC_WEEKDAY_SUNDAY     7U

/* ========== Timer Channel Macros ========== */
#define TIM_CHANNEL_1  0x00000000U
#define TIM_CHANNEL_2  0x00000004U
#define TIM_CHANNEL_3  0x00000008U
#define TIM_CHANNEL_4  0x0000000CU

/* ========== TIM Macro Aliases ========== */
#define __HAL_TIM_SET_AUTORELOAD(__HANDLE__, __AUTORELOAD__) \
    TIM_SetAutoreload((__HANDLE__)->Instance, (__AUTORELOAD__))

#define __HAL_TIM_SET_COMPARE(__HANDLE__, __CHANNEL__, __COMPARE__) \
    do { \
        switch (__CHANNEL__) { \
            case TIM_CHANNEL_1: TIM_SetCompare1((__HANDLE__)->Instance, (__COMPARE__)); break; \
            case TIM_CHANNEL_2: TIM_SetCompare2((__HANDLE__)->Instance, (__COMPARE__)); break; \
            case TIM_CHANNEL_3: TIM_SetCompare3((__HANDLE__)->Instance, (__COMPARE__)); break; \
            case TIM_CHANNEL_4: TIM_SetCompare4((__HANDLE__)->Instance, (__COMPARE__)); break; \
        } \
    } while(0)

/* ========== Handle Externs (defined in periph_init.c) ========== */
extern I2C_HandleTypeDef hi2c1;
extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;
extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim3;
extern TIM_HandleTypeDef htim4;
extern TIM_HandleTypeDef htim_sys;  /* Software 250ms system timer (no HW instance) */
extern ADC_HandleTypeDef hadc;
extern RTC_HandleTypeDef hrtc;
extern DMA_HandleTypeDef hdma_adc;
extern DMA_HandleTypeDef hdma_usart2_rx;

/* SysTick counter for delay */
extern volatile uint32_t sys_tick_ms;

/* ========== HAL Function Prototypes ========== */

/* System */
void HAL_Init(void);
void HAL_Delay(uint32_t Delay);

/* GPIO */
void HAL_GPIO_WritePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin, uint8_t PinState);
uint8_t HAL_GPIO_ReadPin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin);

/* I2C */
void sw_i2c_init(void);  /* Software I2C on PB8(SCL)/PB9(SDA) */
void sw_i2c_start(void);
void sw_i2c_stop(void);
uint8_t sw_i2c_send_byte(uint8_t byte);
uint8_t sw_i2c_read_byte(uint8_t ack);
uint8_t HAL_I2C_Master_Transmit(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint8_t *pData, uint16_t Size, uint32_t Timeout);
uint8_t HAL_I2C_Master_Receive(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint8_t *pData, uint16_t Size, uint32_t Timeout);
uint8_t HAL_I2C_Mem_Write(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint16_t MemAddress, uint16_t MemAddSize, uint8_t *pData, uint16_t Size, uint32_t Timeout);
uint8_t HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint32_t Trials, uint32_t Timeout);

/* UART */
uint8_t HAL_UART_Transmit(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size, uint32_t Timeout);
uint8_t HAL_UART_Receive_DMA(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size);
void uart_dma_poll(void);  /* Call from main loop — processes all pending DMA bytes */
extern volatile uint32_t dma_bytes_seen;  /* debug: total bytes from DMA */

/* TIM */
uint8_t HAL_TIM_Base_Start(TIM_HandleTypeDef *htim);
uint8_t HAL_TIM_Base_Stop(TIM_HandleTypeDef *htim);
uint8_t HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *htim);
uint8_t HAL_TIM_Base_Stop_IT(TIM_HandleTypeDef *htim);
uint8_t HAL_TIM_PWM_Start(TIM_HandleTypeDef *htim, uint32_t Channel);
uint8_t HAL_TIM_PWM_Stop(TIM_HandleTypeDef *htim, uint32_t Channel);

/* ADC */
uint8_t HAL_ADC_Start_DMA(ADC_HandleTypeDef *hadc, uint32_t *pData, uint32_t Length);

/* RTC */
uint8_t HAL_RTC_SetTime(RTC_HandleTypeDef *hrtc, RTC_TimeTypeDef *sTime, uint32_t Format);
uint8_t HAL_RTC_GetTime(RTC_HandleTypeDef *hrtc, RTC_TimeTypeDef *sTime, uint32_t Format);
uint8_t HAL_RTC_SetDate(RTC_HandleTypeDef *hrtc, RTC_DateTypeDef *sDate, uint32_t Format);
uint8_t HAL_RTC_GetDate(RTC_HandleTypeDef *hrtc, RTC_DateTypeDef *sDate, uint32_t Format);
uint8_t HAL_RTC_SetAlarm_IT(RTC_HandleTypeDef *hrtc, RTC_AlarmTypeDef *sAlarm, uint32_t Format);

/* NVIC */
void HAL_NVIC_SetPriority(uint8_t IRQn, uint8_t PreemptPriority, uint8_t SubPriority);
void HAL_NVIC_EnableIRQ(uint8_t IRQn);

/* PWR */
void HAL_PWR_EnableBkUpAccess(void);

/* RTC Init */
void HAL_RTC_Init(void);

/* Callback declarations (implemented in main.c) */
extern void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim);
extern void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin);
extern void HAL_RTC_AlarmAEventCallback(RTC_HandleTypeDef *hrtc);
extern void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc);

#endif /* __HAL_COMPAT_H */
