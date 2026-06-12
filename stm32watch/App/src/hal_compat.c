#include "hal_compat.h"
#include "system.h"
#include "misc.h"

/* ========== Global Variables ========== */
volatile uint32_t sys_tick_ms = 0;

/* ========== Software I2C (PB6=SCL, PB7=SDA) for MPU6050/MAX30102 ========== */

#define SW_I2C_SCL_PORT  GPIOB
#define SW_I2C_SCL_PIN   GPIO_Pin_6
#define SW_I2C_SDA_PORT  GPIOB
#define SW_I2C_SDA_PIN   GPIO_Pin_7

#define SCL_HIGH()  do { GPIO_WriteBit(SW_I2C_SCL_PORT, SW_I2C_SCL_PIN, Bit_SET); \
                         uint32_t _ct = 0; \
                         while (!GPIO_ReadInputDataBit(SW_I2C_SCL_PORT, SW_I2C_SCL_PIN) && _ct < 5000) _ct++; \
                     } while(0)
#define SCL_LOW()   GPIO_WriteBit(SW_I2C_SCL_PORT, SW_I2C_SCL_PIN, Bit_RESET)
#define SDA_HIGH()  GPIO_WriteBit(SW_I2C_SDA_PORT, SW_I2C_SDA_PIN, Bit_SET)
#define SDA_LOW()   GPIO_WriteBit(SW_I2C_SDA_PORT, SW_I2C_SDA_PIN, Bit_RESET)
#define SDA_READ()  GPIO_ReadInputDataBit(SW_I2C_SDA_PORT, SW_I2C_SDA_PIN)

void sw_i2c_init(void)
{
    /* GPIO is already initialized by ssd1306_Init — no action needed */
}

void sw_i2c_start(void)
{
    SDA_HIGH();
    /* t_SU;STA >= 0.6us: SDA must be HIGH for 0.6us before SCL rises.
       Without this delay, the MAX30102 does not recognize the repeated
       START and NACKs every read — all bytes return 0xFF (262143). */
    for (volatile int _d = 0; _d < 72; _d++);   /* ~1us @ 72MHz */
    SCL_HIGH();
    SDA_LOW();
    /* t_HD;STA >= 0.6us: SDA must stay LOW for 0.6us before SCL falls */
    for (volatile int _d = 0; _d < 72; _d++);   /* ~1us @ 72MHz */
    SCL_LOW();
}

void sw_i2c_stop(void)
{
    SDA_LOW();
    for (volatile int _d = 0; _d < 14; _d++);  /* ~200ns */
    SCL_HIGH();
    /* t_SU;STO >= 0.6us */
    for (volatile int _d = 0; _d < 72; _d++);  /* ~1us */
    SDA_HIGH();
}

uint8_t sw_i2c_send_byte(uint8_t byte)
{
    for (uint8_t i = 0; i < 8; i++) {
        if (byte & (0x80 >> i))
            SDA_HIGH();
        else
            SDA_LOW();
        /* t_SU;DAT >= 100ns: data must be stable before SCL rises */
        for (volatile int _d = 0; _d < 14; _d++);  /* ~200ns @ 72MHz */
        SCL_HIGH();
        SCL_LOW();
    }
    /* Read ACK */
    SDA_HIGH();
    for (volatile int _d = 0; _d < 14; _d++);  /* ~200ns */
    SCL_HIGH();
    uint8_t ack = (SDA_READ() == 0) ? 0 : 1;
    SCL_LOW();
    return ack;
}

uint8_t sw_i2c_read_byte(uint8_t ack)
{
    uint8_t byte = 0;
    SDA_HIGH();
    for (uint8_t i = 0; i < 8; i++) {
        SCL_HIGH();
        byte = (byte << 1) | SDA_READ();
        SCL_LOW();
        for (volatile int _d = 0; _d < 14; _d++);  /* ~200ns */
    }
    /* Send ACK/NACK */
    if (ack)
        SDA_LOW();
    else
        SDA_HIGH();
    for (volatile int _d = 0; _d < 14; _d++);  /* ~200ns */
    SCL_HIGH();
    SCL_LOW();
    SDA_HIGH();
    return byte;
}

/* Handle instances */
I2C_HandleTypeDef hi2c1;
UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;
TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim4;
TIM_HandleTypeDef htim_sys;  /* Software 250ms system timer (no HW instance) */
ADC_HandleTypeDef hadc;
RTC_HandleTypeDef hrtc;
DMA_HandleTypeDef hdma_adc;
DMA_HandleTypeDef hdma_usart2_rx;

/* ========== RTC Calendar Helpers ========== */

/* Days in each month (non-leap year) */
static const uint8_t days_in_month[12] = {31,28,31,30,31,30,31,31,30,31,30,31};

static uint8_t is_leap_year(uint16_t year)
{
    return ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
}

static uint8_t get_days_in_month(uint8_t month, uint16_t year)
{
    if (month == 2 && is_leap_year(year))
        return 29;
    return days_in_month[month - 1];
}

/* Convert date/time to seconds since 2000-01-01 00:00:00 */
static uint32_t datetime_to_counter(uint8_t year, uint8_t month, uint8_t date,
                                     uint8_t hours, uint8_t minutes, uint8_t seconds)
{
    uint32_t total_days = 0;
    uint16_t full_year = 2000 + year;

    /* Count days from 2000-01-01 to the beginning of the given year */
    for (uint16_t y = 2000; y < full_year; y++) {
        total_days += is_leap_year(y) ? 366 : 365;
    }

    /* Count days from the beginning of the year to the given month */
    for (uint8_t m = 1; m < month; m++) {
        total_days += get_days_in_month(m, full_year);
    }

    /* Add days in current month (date is 1-based, so subtract 1) */
    total_days += (date - 1);

    return total_days * 86400UL + hours * 3600UL + minutes * 60UL + seconds;
}

/* Convert seconds since 2000-01-01 back to date/time */
static void counter_to_datetime(uint32_t counter,
                                 uint8_t *year, uint8_t *month, uint8_t *date,
                                 uint8_t *hours, uint8_t *minutes, uint8_t *seconds)
{
    *seconds = counter % 60;
    counter /= 60;
    *minutes = counter % 60;
    counter /= 60;
    *hours = counter % 24;
    counter /= 24; /* now counter = days since 2000-01-01 */

    uint16_t y = 2000;
    while (1) {
        uint16_t days_in_year = is_leap_year(y) ? 366 : 365;
        if (counter < days_in_year)
            break;
        counter -= days_in_year;
        y++;
    }
    *year = (uint8_t)(y - 2000);

    uint8_t m = 1;
    while (1) {
        uint8_t dim = get_days_in_month(m, y);
        if (counter < dim)
            break;
        counter -= dim;
        m++;
    }
    *month = m;
    *date = (uint8_t)(counter + 1);
}

/* Compute day of week (1=Monday..7=Sunday) for a given date */
static uint8_t compute_weekday(uint8_t year, uint8_t month, uint8_t date)
{
    /* Tomohiko Sakamoto's algorithm */
    uint16_t y = 2000 + year;
    static int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (month < 3) y--;
    int w = (y + y/4 - y/100 + y/400 + t[month-1] + date) % 7;
    /* Convert: 0=Sunday..6=Saturday -> 1=Monday..7=Sunday */
    return (w == 0) ? 7 : w;
}

/* BKP register magic number indicating valid time is stored */
#define BKP_MAGIC       0xA5A5
#define BKP_MAGIC_REG   BKP_DR1
#define BKP_DATE_REG    BKP_DR2  /* Packed: (year<<16)|(month<<8)|date */
#define BKP_FLAGS_REG   BKP_DR3  /* Packed: (hour<<16)|(min<<8)|sec at last SetTime */

static uint32_t rtc_base_counter = 0; /* Counter value at last SetTime */
static uint8_t  rtc_base_year = 0, rtc_base_month = 1, rtc_base_date = 1;
static uint8_t  rtc_base_hours = 0, rtc_base_minutes = 0, rtc_base_seconds = 0;

static void rtc_save_base(void)
{
    PWR_BackupAccessCmd(ENABLE);
    BKP_WriteBackupRegister(BKP_MAGIC_REG, BKP_MAGIC);
    BKP_WriteBackupRegister(BKP_DATE_REG,
        ((uint32_t)rtc_base_year << 16) | ((uint32_t)rtc_base_month << 8) | rtc_base_date);
    BKP_WriteBackupRegister(BKP_FLAGS_REG,
        ((uint32_t)rtc_base_hours << 16) | ((uint32_t)rtc_base_minutes << 8) | rtc_base_seconds);
}

static uint8_t rtc_load_base(void)
{
    if (BKP_ReadBackupRegister(BKP_MAGIC_REG) != BKP_MAGIC)
        return 0;

    uint32_t date_reg = BKP_ReadBackupRegister(BKP_DATE_REG);
    uint32_t flags_reg = BKP_ReadBackupRegister(BKP_FLAGS_REG);

    rtc_base_year   = (date_reg >> 16) & 0xFF;
    rtc_base_month  = (date_reg >> 8) & 0xFF;
    rtc_base_date   = date_reg & 0xFF;
    rtc_base_hours   = (flags_reg >> 16) & 0xFF;
    rtc_base_minutes = (flags_reg >> 8) & 0xFF;
    rtc_base_seconds = flags_reg & 0xFF;

    /* Recalculate the base counter from stored date/time */
    rtc_base_counter = datetime_to_counter(rtc_base_year, rtc_base_month, rtc_base_date,
                                            rtc_base_hours, rtc_base_minutes, rtc_base_seconds);
    return 1;
}

/* ========== System ========== */

void HAL_Init(void)
{
    sys_tick_ms = 0;
    SysTick_Config(SystemCoreClock / 1000);
}

void HAL_Delay(uint32_t Delay)
{
    uint32_t start = sys_tick_ms;
    while ((sys_tick_ms - start) < Delay);
}

/* ========== GPIO ========== */

void HAL_GPIO_WritePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin, uint8_t PinState)
{
    GPIO_WriteBit(GPIOx, GPIO_Pin, (BitAction)PinState);
}

uint8_t HAL_GPIO_ReadPin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin)
{
    return GPIO_ReadInputDataBit(GPIOx, GPIO_Pin);
}

/* ========== I2C (Software bit-banged on PB6=SCL, PB7=SDA) ========== */

uint8_t HAL_I2C_Master_Transmit(I2C_HandleTypeDef *hi2c, uint16_t DevAddress,
                                 uint8_t *pData, uint16_t Size, uint32_t Timeout)
{
    (void)hi2c; (void)Timeout;
    sw_i2c_start();
    sw_i2c_send_byte((uint8_t)DevAddress);
    for (uint16_t i = 0; i < Size; i++)
        sw_i2c_send_byte(pData[i]);
    sw_i2c_stop();
    return 0;
}

uint8_t HAL_I2C_Master_Receive(I2C_HandleTypeDef *hi2c, uint16_t DevAddress,
                                uint8_t *pData, uint16_t Size, uint32_t Timeout)
{
    (void)hi2c; (void)Timeout;
    sw_i2c_start();
    sw_i2c_send_byte((uint8_t)DevAddress | 0x01);
    for (uint16_t i = 0; i < Size; i++)
        pData[i] = sw_i2c_read_byte(i < Size - 1 ? 1 : 0);
    sw_i2c_stop();
    return 0;
}

uint8_t HAL_I2C_Mem_Write(I2C_HandleTypeDef *hi2c, uint16_t DevAddress,
                           uint16_t MemAddress, uint16_t MemAddSize,
                           uint8_t *pData, uint16_t Size, uint32_t Timeout)
{
    (void)hi2c; (void)MemAddSize; (void)Timeout;
    sw_i2c_start();
    sw_i2c_send_byte((uint8_t)DevAddress);
    sw_i2c_send_byte((uint8_t)MemAddress);
    for (uint16_t i = 0; i < Size; i++)
        sw_i2c_send_byte(pData[i]);
    sw_i2c_stop();
    return 0;
}

uint8_t HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *hi2c, uint16_t DevAddress,
                               uint32_t Trials, uint32_t Timeout)
{
    (void)hi2c; (void)Timeout;
    for (uint32_t t = 0; t < Trials; t++) {
        sw_i2c_start();
        if (sw_i2c_send_byte((uint8_t)DevAddress) == 0) {
            sw_i2c_stop();
            return 0;
        }
        sw_i2c_stop();
    }
    return 1;
}

/* ========== UART ========== */

uint8_t HAL_UART_Transmit(UART_HandleTypeDef *huart, uint8_t *pData,
                           uint16_t Size, uint32_t Timeout)
{
    for (uint16_t i = 0; i < Size; i++) {
        USART_SendData(huart->Instance, pData[i]);
        while (USART_GetFlagStatus(huart->Instance, USART_FLAG_TXE) == RESET);
    }
    return 0;
}

/* Large circular DMA buffer for USART2 RX — never restarts */
static uint8_t dma_rx_buf[210];
static volatile uint16_t dma_rx_pos = 0;

uint8_t HAL_UART_Receive_DMA(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size)
{
    (void)pData; (void)Size; /* ignored — we use our own 210-byte buffer */

    /* USART2_RX on DMA1 Channel 6 — circular, no DMA interrupt */
    DMA_InitTypeDef DMA_InitStruct;

    DMA_DeInit(DMA1_Channel6);
    DMA_InitStruct.DMA_PeripheralBaseAddr = (uint32_t)&(huart->Instance->DR);
    DMA_InitStruct.DMA_MemoryBaseAddr = (uint32_t)dma_rx_buf;
    DMA_InitStruct.DMA_DIR = DMA_DIR_PeripheralSRC;
    DMA_InitStruct.DMA_BufferSize = sizeof(dma_rx_buf);
    DMA_InitStruct.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    DMA_InitStruct.DMA_MemoryInc = DMA_MemoryInc_Enable;
    DMA_InitStruct.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte;
    DMA_InitStruct.DMA_MemoryDataSize = DMA_MemoryDataSize_Byte;
    DMA_InitStruct.DMA_Mode = DMA_Mode_Circular;
    DMA_InitStruct.DMA_Priority = DMA_Priority_High;
    DMA_InitStruct.DMA_M2M = DMA_M2M_Disable;
    DMA_Init(DMA1_Channel6, &DMA_InitStruct);
    DMA_Cmd(DMA1_Channel6, ENABLE);

    USART_DMACmd(huart->Instance, USART_DMAReq_Rx, ENABLE);

    dma_rx_pos = 0;
    return 0;
}

/* Main-loop polling: assemble 21-byte frames from circular DMA buffer */
volatile uint32_t dma_poll_loops = 0;   /* how many times main loop entered poll */
volatile uint32_t dma_bytes_seen = 0;   /* total bytes processed from DMA buffer */

void uart_dma_poll(void)
{
    extern volatile uint32_t ble_rx_count;
    extern volatile uint8_t ble_last_type;
    extern System sys;

    uint16_t pos = sizeof(dma_rx_buf) - DMA_GetCurrDataCounter(DMA1_Channel6);
    dma_poll_loops++;

    while (dma_rx_pos != pos) {
        dma_bytes_seen++;
        /* Shift in one byte at a time, sliding window for frame detection */
        for (int i = 0; i < 20; i++)
            sys.RxBuffer[i] = sys.RxBuffer[i + 1];
        sys.RxBuffer[20] = dma_rx_buf[dma_rx_pos];
        dma_rx_pos = (dma_rx_pos + 1) % sizeof(dma_rx_buf);

        /* Frame detected when first byte == last byte (0xA0, 0xB1, 0xC2, etc.) */
        if (sys.RxBuffer[0] != 0 && sys.RxBuffer[0] == sys.RxBuffer[20]) {
            ble_rx_count++;
            ble_last_type = sys.RxBuffer[0];
            RxParser(&sys);
            memset(sys.RxBuffer, 0, 21);
        }
    }
}

/* ========== TIM ========== */

uint8_t HAL_TIM_Base_Start(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == 0) return 0; /* software timer, no HW */
    TIM_Cmd(htim->Instance, ENABLE);
    return 0;
}

uint8_t HAL_TIM_Base_Stop(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == 0) return 0; /* software timer, no HW */
    TIM_Cmd(htim->Instance, DISABLE);
    return 0;
}

uint8_t HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == 0) return 0; /* software timer, no HW */
    TIM_ClearITPendingBit(htim->Instance, TIM_IT_Update);
    TIM_ITConfig(htim->Instance, TIM_IT_Update, ENABLE);
    TIM_Cmd(htim->Instance, ENABLE);
    return 0;
}

uint8_t HAL_TIM_Base_Stop_IT(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == 0) return 0; /* software timer, no HW */
    TIM_ITConfig(htim->Instance, TIM_IT_Update, DISABLE);
    TIM_Cmd(htim->Instance, DISABLE);
    return 0;
}

uint8_t HAL_TIM_PWM_Start(TIM_HandleTypeDef *htim, uint32_t Channel)
{
    /* Enable the TIM main output (for advanced timers like TIM1) */
    TIM_CtrlPWMOutputs(htim->Instance, ENABLE);

    /* Enable the corresponding CC output */
    switch (Channel) {
        case TIM_CHANNEL_1:
            TIM_CCxCmd(htim->Instance, TIM_Channel_1, TIM_CCx_Enable);
            break;
        case TIM_CHANNEL_2:
            TIM_CCxCmd(htim->Instance, TIM_Channel_2, TIM_CCx_Enable);
            break;
        case TIM_CHANNEL_3:
            TIM_CCxCmd(htim->Instance, TIM_Channel_3, TIM_CCx_Enable);
            break;
        case TIM_CHANNEL_4:
            TIM_CCxCmd(htim->Instance, TIM_Channel_4, TIM_CCx_Enable);
            break;
    }

    TIM_Cmd(htim->Instance, ENABLE);
    return 0;
}

uint8_t HAL_TIM_PWM_Stop(TIM_HandleTypeDef *htim, uint32_t Channel)
{
    switch (Channel) {
        case TIM_CHANNEL_1:
            TIM_CCxCmd(htim->Instance, TIM_Channel_1, TIM_CCx_Disable);
            break;
        case TIM_CHANNEL_2:
            TIM_CCxCmd(htim->Instance, TIM_Channel_2, TIM_CCx_Disable);
            break;
        case TIM_CHANNEL_3:
            TIM_CCxCmd(htim->Instance, TIM_Channel_3, TIM_CCx_Disable);
            break;
        case TIM_CHANNEL_4:
            TIM_CCxCmd(htim->Instance, TIM_Channel_4, TIM_CCx_Disable);
            break;
    }
    TIM_CtrlPWMOutputs(htim->Instance, DISABLE);
    return 0;
}

/* ========== ADC ========== */

uint8_t HAL_ADC_Start_DMA(ADC_HandleTypeDef *hadc, uint32_t *pData, uint32_t Length)
{
    /* DMA1 Channel 1 for ADC1 */
    DMA_InitTypeDef DMA_InitStruct;

    DMA_DeInit(DMA1_Channel1);
    DMA_InitStruct.DMA_PeripheralBaseAddr = (uint32_t)&(hadc->Instance->DR);
    DMA_InitStruct.DMA_MemoryBaseAddr = (uint32_t)pData;
    DMA_InitStruct.DMA_DIR = DMA_DIR_PeripheralSRC;
    DMA_InitStruct.DMA_BufferSize = Length;
    DMA_InitStruct.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    DMA_InitStruct.DMA_MemoryInc = DMA_MemoryInc_Enable;
    DMA_InitStruct.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Word;
    DMA_InitStruct.DMA_MemoryDataSize = DMA_MemoryDataSize_Word;
    DMA_InitStruct.DMA_Mode = DMA_Mode_Circular;
    DMA_InitStruct.DMA_Priority = DMA_Priority_High;
    DMA_InitStruct.DMA_M2M = DMA_M2M_Disable;
    DMA_Init(DMA1_Channel1, &DMA_InitStruct);
    DMA_Cmd(DMA1_Channel1, ENABLE);

    ADC_DMACmd(hadc->Instance, ENABLE);
    ADC_ExternalTrigConvCmd(hadc->Instance, ENABLE);

    return 0;
}

/* ========== RTC ========== */

uint8_t HAL_RTC_SetTime(RTC_HandleTypeDef *hrtc, RTC_TimeTypeDef *sTime, uint32_t Format)
{
    (void)Format; /* always BIN */
    rtc_base_hours = sTime->Hours;
    rtc_base_minutes = sTime->Minutes;
    rtc_base_seconds = sTime->Seconds;

    /* Recalculate base counter from current date + new time */
    uint32_t new_counter = datetime_to_counter(rtc_base_year, rtc_base_month, rtc_base_date,
                                                sTime->Hours, sTime->Minutes, sTime->Seconds);
    rtc_base_counter = new_counter;

    RTC_WaitForLastTask();
    RTC_SetCounter(new_counter);
    RTC_WaitForLastTask();

    rtc_save_base();
    return 0;
}

uint8_t HAL_RTC_GetTime(RTC_HandleTypeDef *hrtc, RTC_TimeTypeDef *sTime, uint32_t Format)
{
    (void)Format;
    uint32_t counter = RTC_GetCounter();
    uint8_t y, m, d, h, min, s;
    counter_to_datetime(counter, &y, &m, &d, &h, &min, &s);

    sTime->Hours = h;
    sTime->Minutes = min;
    sTime->Seconds = s;
    sTime->SubSeconds = 0;
    return 0;
}

uint8_t HAL_RTC_SetDate(RTC_HandleTypeDef *hrtc, RTC_DateTypeDef *sDate, uint32_t Format)
{
    (void)Format;
    rtc_base_year = sDate->Year;
    rtc_base_month = sDate->Month;
    rtc_base_date = sDate->Date;

    /* Recalculate base counter from new date + current time */
    uint32_t new_counter = datetime_to_counter(sDate->Year, sDate->Month, sDate->Date,
                                                rtc_base_hours, rtc_base_minutes, rtc_base_seconds);
    rtc_base_counter = new_counter;

    RTC_WaitForLastTask();
    RTC_SetCounter(new_counter);
    RTC_WaitForLastTask();

    rtc_save_base();
    return 0;
}

uint8_t HAL_RTC_GetDate(RTC_HandleTypeDef *hrtc, RTC_DateTypeDef *sDate, uint32_t Format)
{
    (void)Format;
    uint32_t counter = RTC_GetCounter();
    uint8_t y, m, d, h, min, s;
    counter_to_datetime(counter, &y, &m, &d, &h, &min, &s);

    sDate->Year = y;
    sDate->Month = m;
    sDate->Date = d;
    sDate->WeekDay = compute_weekday(y, m, d);
    return 0;
}

uint8_t HAL_RTC_SetAlarm_IT(RTC_HandleTypeDef *hrtc, RTC_AlarmTypeDef *sAlarm, uint32_t Format)
{
    (void)Format;
    uint32_t current_counter = RTC_GetCounter();
    uint8_t cy, cm, cd, ch, cmin, cs;
    counter_to_datetime(current_counter, &cy, &cm, &cd, &ch, &cmin, &cs);

    /* Determine alarm date: if date/weekday is masked, use tomorrow when alarm time < current time */
    uint8_t alarm_date = cd;
    uint8_t alarm_month = cm;
    uint8_t alarm_year = cy;

    /* If date/weekday is not masked, use the specified weekday (approximate as same day) */
    if (!(sAlarm->AlarmMask & RTC_ALARMMASK_DATEWEEKDAY)) {
        /* Find next occurrence of this weekday */
        uint8_t current_wday = compute_weekday(cy, cm, cd);
        uint8_t target_wday = sAlarm->AlarmDateWeekDay;
        int8_t days_ahead = (int8_t)target_wday - (int8_t)current_wday;
        if (days_ahead <= 0) days_ahead += 7;

        /* Advance days */
        uint32_t future_counter = current_counter + (uint32_t)days_ahead * 86400UL;
        counter_to_datetime(future_counter, &alarm_year, &alarm_month, &alarm_date,
                           &ch, &cmin, &cs);
    }

    /* Compute alarm counter value */
    uint8_t a_hours = (sAlarm->AlarmMask & RTC_ALARMMASK_HOURS) ? ch : sAlarm->AlarmTime.Hours;
    uint8_t a_mins  = (sAlarm->AlarmMask & RTC_ALARMMASK_MINUTES) ? cmin : sAlarm->AlarmTime.Minutes;
    uint8_t a_secs  = (sAlarm->AlarmMask & RTC_ALARMMASK_SECONDS) ? cs : sAlarm->AlarmTime.Seconds;

    uint32_t alarm_counter = datetime_to_counter(alarm_year, alarm_month, alarm_date,
                                                  a_hours, a_mins, a_secs);

    /* If the computed alarm is in the past (and no masking), add a day */
    if (alarm_counter <= current_counter) {
        alarm_counter += 86400UL;
    }

    /* Configure RTC alarm */
    RTC_WaitForLastTask();
    RTC_SetAlarm(alarm_counter);
    RTC_WaitForLastTask();

    /* Enable RTC alarm interrupt */
    RTC_ITConfig(RTC_IT_ALR, ENABLE);
    RTC_WaitForLastTask();

    /* Enable RTC interrupt in NVIC */
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel = RTC_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStruct.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    return 0;
}

/* ========== NVIC ========== */

void HAL_NVIC_SetPriority(uint8_t IRQn, uint8_t PreemptPriority, uint8_t SubPriority)
{
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel = IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority = PreemptPriority;
    NVIC_InitStruct.NVIC_IRQChannelSubPriority = SubPriority;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    /* Note: this doesn't actually set priority, just stores for EnableIRQ */
    /* For proper priority, call NVIC_Init directly */
    (void)NVIC_InitStruct;
    NVIC_SetPriority((IRQn_Type)IRQn, NVIC_EncodePriority(NVIC_GetPriorityGrouping(),
                        PreemptPriority, SubPriority));
}

void HAL_NVIC_EnableIRQ(uint8_t IRQn)
{
    NVIC_EnableIRQ((IRQn_Type)IRQn);
}

/* ========== PWR ========== */

void HAL_PWR_EnableBkUpAccess(void)
{
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_PWR | RCC_APB1Periph_BKP, ENABLE);
    PWR_BackupAccessCmd(ENABLE);
}

/* ========== RTC Init Helper (called from periph_init.c) ========== */
void HAL_RTC_Init(void)
{
    /* Enable PWR and BKP clocks */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_PWR | RCC_APB1Periph_BKP, ENABLE);
    PWR_BackupAccessCmd(ENABLE);

    /* Configure LSE */
    RCC_LSEConfig(RCC_LSE_ON);
    uint32_t timeout = 500000;
    while (RCC_GetFlagStatus(RCC_FLAG_LSERDY) == RESET && --timeout);
    if (timeout == 0) {
        /* LSE failed, fall back to LSI */
        RCC_LSICmd(ENABLE);
        while (RCC_GetFlagStatus(RCC_FLAG_LSIRDY) == RESET);
        RCC_RTCCLKConfig(RCC_RTCCLKSource_LSI);
    } else {
        RCC_RTCCLKConfig(RCC_RTCCLKSource_LSE);
    }

    RCC_RTCCLKCmd(ENABLE);
    RTC_WaitForSynchro();
    RTC_WaitForLastTask();

    /* Set prescaler: LSE=32768Hz -> 32767+1 = 1Hz tick */
    RTC_SetPrescaler(32767);
    RTC_WaitForLastTask();

    /* Try to restore time from BKP registers */
    rtc_load_base();
}
