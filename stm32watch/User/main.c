/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "periph_init.h"

/* Private includes ----------------------------------------------------------*/
#include "ey_iran.h"
#include "MPU6050.h"
#include "Kalman.h"
#include "max30102_for_stm32_hal.h"
#include "health_algo.h"
#include "ssd1306.h"
#include "fonts.h"
#include "stdio.h"
#include "pages.h"
#include "xfer.h"
#include "system.h"

/* Private define ------------------------------------------------------------*/

#define SYSTEM_TIMER      htim_sys
#define KALMAN_TIMER      htim2
#define SCREEN_TIMER      htim4
#define BUZZER_TIMER      htim3
#define VIBMOT_TIMER      htim1

#define SCREEN_TIMER_RESET (TIM_SetCounter(TIM4, 0))

/* Private variables ---------------------------------------------------------*/
System sys;

int display_fake_delay = 0;
int timeout_counter = 0;
int _index = 0;
volatile uint8_t sys_tick_flag = 0;
volatile uint32_t ble_rx_count = 0;
volatile uint8_t ble_last_type = 0;

uint32_t adcVals[128];
uint32_t sum = 0;

max30102_t max30102;
uint8_t en_reg[2] = {0};
volatile uint8_t max30102_status = 0;  /* 0=not tried, 1=OK, 2=failed */
uint8_t max_diag[5] = {0};  /* diagnostic register readback */
volatile uint32_t max_read_count = 0;  /* total FIFO reads */
volatile uint32_t max_data_count = 0;  /* reads with num_samples > 0 */
uint8_t max_int_status[2] = {0};  /* interrupt status registers 0x00, 0x01 */

MPU_ConfigTypeDef myMpuConfig;
RawData_Def myAccelRaw, myGyroRaw;
KalmanScaler KAccel;
Kalman2D1R KGyro;

/* Private function prototypes -----------------------------------------------*/
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim);
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin);
void HAL_RTC_AlarmAEventCallback(RTC_HandleTypeDef *hrtc);
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc);
void max30102_turn_on(void);
void max30102_turn_off(void);
void set_vib(int freq, int duration);
void set_tone(int freq, int duration);
void set_tone_vib(int freq, int duration);
void beeb_beeb(System* sys, int freq, int duration);
void MHAL_Delay(uint32_t Delay);

int main(void)
{
    HAL_Init();
    Periph_Init();

    /* OLED display */
    ssd1306_Init(&hi2c1);

    /* MPU6050 init */
    MPU6050_Init(&hi2c1);
    myMpuConfig.Accel_Full_Scale = AFS_SEL_4g;
    myMpuConfig.ClockSource = Internal_8MHz;
    myMpuConfig.CONFIG_DLPF = DLPF_94A_98G_Hz;
    myMpuConfig.Gyro_Full_Scale = FS_SEL_2000;
    myMpuConfig.Sleep_Mode_Bit = 0;
    MPU6050_Config(&myMpuConfig);

    /* System initiation */
    sys = sys_init();
    sys.state = home;
    setScreenEable(&sys, 1);
    HAL_TIM_Base_Start_IT(&KALMAN_TIMER);
    HAL_TIM_Base_Start_IT(&SYSTEM_TIMER);

    /* Battery ADC */
    HAL_ADC_Start_DMA(&hadc, adcVals, 128);

    /* Bluetooth DMA receive */
    HAL_UART_Receive_DMA(&BLUETOOTH_UART, sys.RxBuffer, RX_BUFFER_SIZE);

    /* Kalman filter init */
    kalman_scaler_init(&KAccel, 0.8, 900);
    kalman_2d1r_init(&KGyro, 0.1, 1);

    /* MAX30102 already powered on in Periph_Init (PC13 HIGH) */
    health_algo_init();

    while (1)
    {
        /* Poll Bluetooth DMA — process all pending bytes */
        uart_dma_poll();

        /* MAX30102: poll FIFO every ~8ms (125Hz) if sensor is initialized */
        if (max30102_status == 1 || max30102_status == 2) {
            static uint32_t max_poll_timer = 0;
            if ((sys_tick_ms - max_poll_timer) >= 8) {
                max_poll_timer = sys_tick_ms;
                max_read_count++;
                max30102_read_fifo(&max30102);
                if (max30102._num_samples > 0) {
                    max_data_count += max30102._num_samples;
                    for (int hi = 0; hi < max30102._num_samples; hi++) {
                        health_algo_feed(max30102._ir_samples[hi], max30102._red_samples[hi]);
                    }
                    sys.debug_ir = max30102._ir_samples[max30102._num_samples - 1];
                    sys.debug_red = max30102._red_samples[max30102._num_samples - 1];
                } else {
                    /* No data — read interrupt status and mode to check if sensor is alive */
                    max30102_read(&max30102, 0x00, &max_int_status[0], 1);
                    max30102_read(&max30102, 0x01, &max_int_status[1], 1);
                    max30102_read(&max30102, 0x09, &max_diag[1], 1);  /* MODE_CONFIG */
                }
                /* MCU-only health algorithm — no phone dependency */
                {
                    if (health_algo_finger_present()) {
                        uint8_t algo_hr = health_algo_get_hr();
                        if (algo_hr > 0) {
                            sys.heart_beat = algo_hr;
                        }
                        sys.SpO2 = health_algo_get_spo2();
                    } else {
                        sys.heart_beat = 0;
                        sys.SpO2 = 0;
                    }
                }
                /* Live diagnostic readback */
                max30102_read(&max30102, 0x04, &max_diag[4], 1);  /* FIFO_WR_PTR */
            }
        }

        if(sys_tick_flag){
            sys_tick_flag = 0;

            /* Read MPU6050 + Kalman + pedometer */
            MPU6050_Get_RawData(&myAccelRaw, &myGyroRaw);
            KAccel.z_x = myAccelRaw.x;
            kalman_scaler_update(&KAccel);
            sys.debug_accel = myAccelRaw.x;
            sys.debug_kalman = (int16_t)KAccel.x_hat;
            if((KAccel.x_hat >= -150) && (!getPedFlag(&sys))){
                setPedFlag(&sys, 1);
                sys.pedometer += 1;
            }
            else if((KAccel.x_hat < -250) && (getPedFlag(&sys))){
                setPedFlag(&sys, 0);
            }

            sys.battery = map(sys.voltage, 3000, 3907, 0, 100);
            switch (sys.state)
            {
                case ack_waiting:
                        render_ack_waiting(&sys);
                    break;
                case hello:
                        if(display_fake_delay<16){
                            render_connected(&sys);
                            display_fake_delay++;
                        }
                        else{
                            sys.state = home;
                            display_fake_delay = 0;
                        }
                    break;
                case home:
                        HAL_RTC_GetTime(&hrtc, &sys.Time, RTC_FORMAT_BIN);
                        HAL_RTC_GetDate(&hrtc, &sys.Date, RTC_FORMAT_BIN);
                        render_home(&sys);
                    break;
                case bloody_hell:
                        render_bloody_hell(&sys);
                    break;
                case pedomedo:
                        render_pedomedo(&sys);
                    break;
                case about:
                        render_about(&sys);
                    break;
                case ringing:
                        render_ringing(&sys);
                    break;
            }
            /* Connection status managed in RxParser (0xA0, 0xF5 packets) */
        }

        if(getRinging(&sys)){
            for(int thisNote=0; thisNote<sizeof(melody)/sizeof(int); thisNote++){
                beeb_beeb(&sys, melody[thisNote], 1200/noteDurations[thisNote]);
                if(!getRinging(&sys))
                    break;
            }
        }

        /* Send watch status to app every 2s */
        {
            static uint32_t ble_tx_timer = 0;
            if((sys_tick_ms - ble_tx_timer) >= 2000){
                ble_tx_timer = sys_tick_ms;
                TxStatus(&sys);
                sendHealthPacket(&sys);
            }
        }


        /* One-time MAX30102 init after 3s (gives I2C bus time to stabilize) */
        {
            static uint8_t max_init_done = 0;
            static uint32_t max_init_time = 0;
            if (!max_init_done && sys_tick_ms >= 3000 && max_init_time == 0) {
                max_init_time = sys_tick_ms;
            }
            if (!max_init_done && max_init_time != 0 && (sys_tick_ms - max_init_time) >= 100) {
                max_init_done = 1;
                max30102_turn_on();
                DEBUG("MAX30102 init attempted\n\r");
            }
        }
    }
}

/* ========== Callback Implementations ========== */

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){
    if(htim == &KALMAN_TIMER){
        /* MPU6050 read disabled — sensor not connected
        MPU6050_Get_RawData(&myAccelRaw, &myGyroRaw);
        KAccel.z_x = myAccelRaw.x;
        kalman_scaler_update(&KAccel);
        KGyro.z_y = myGyroRaw.y;
        kalman_2d1r_update(&KGyro);
        if((KAccel.x_hat >= 3200)&&(!getPedFlag(&sys))){
            setPedFlag(&sys,1);
            sys.pedometer += 2;
        }
        else if((KAccel.x_hat < 2500)&&(getPedFlag(&sys))){
            setPedFlag(&sys,0);
        }
        */
    }
    else if(htim == &SYSTEM_TIMER){
        sys_tick_flag = 1;
    }
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin){
    if (GPIO_Pin == MAX_INT_Pin) {
        max30102._interrupt_flag = 1;
    }
    else if(GPIO_Pin == KEY4_Pin){
        DEBUG("UP PRESSED \n\r");
        if(!getScreenEable(&sys)){
        }
        else{
            SCREEN_TIMER_RESET;
            switch (sys.state)
            {
                case ack_waiting:
                        sys.state = home;
                    break;
                case home:
                        sys.state = about;
                    break;
                case bloody_hell:
                        sys.state = home;
                        SCREEN_TIMER_RESET;
                        HAL_TIM_Base_Start_IT(&SCREEN_TIMER);
                    break;
                case pedomedo:
                        sys.state = bloody_hell;
                    break;
                case about:
                        sys.state = pedomedo;
                    break;
                case ringing:
                        SCREEN_TIMER_RESET;
                        setRinging(&sys, 0);
                        HAL_TIM_Base_Start_IT(&SCREEN_TIMER);
                        sys.state = home;
                    break;
                default: break;
            }
            beeb_beeb(&sys, 500, 100);
        }
    }
    else if(GPIO_Pin == KEY3_Pin){
        DEBUG("RIGHT PRESSED \n\r");
        if(!getScreenEable(&sys)){
        }
        else{
            SCREEN_TIMER_RESET;
            switch (sys.state)
            {
                case ack_waiting:
                        sys.state = ringing;
                    break;
                case home:
                        sys.state = ack_waiting;
                    break;
                case ringing:
                        SCREEN_TIMER_RESET;
                        setRinging(&sys, 0);
                        HAL_TIM_Base_Start_IT(&SCREEN_TIMER);
                        sys.state = home;
                    break;
                default: break;
            }
            beeb_beeb(&sys, 500, 100);
        }
    }
    else if(GPIO_Pin == KEY2_Pin){
        DEBUG("DOWN PRESSED \n\r");
        if(!getScreenEable(&sys)){
            sys.state = home;
            HAL_TIM_Base_Start_IT(&SCREEN_TIMER);
            setScreenEable(&sys,1);
        }
        else{
            SCREEN_TIMER_RESET;
            switch (sys.state)
            {
                case ack_waiting:
                        sys.ack = 0;
                        TxStatus(&sys);
                        sys.state = home;
                        setScreenEable(&sys,0);
                    break;
                case home:
                        sys.state = bloody_hell;
                    break;
                case bloody_hell:
                        sys.state = pedomedo;
                    break;
                case pedomedo:
                        sys.state = about;
                    break;
                case about:
                        SCREEN_TIMER_RESET;
                        HAL_TIM_Base_Start_IT(&SCREEN_TIMER);
                        sys.state = home;
                    break;
                case ringing:
                        SCREEN_TIMER_RESET;
                        setRinging(&sys, 0);
                        HAL_TIM_Base_Start_IT(&SCREEN_TIMER);
                        sys.state = home;
                    break;
                default: break;
            }
            beeb_beeb(&sys, 500, 100);
        }
    }
    else if(GPIO_Pin == KEY1_Pin){
        DEBUG("LEFT PRESSED \n\r");
        if(!getScreenEable(&sys)){
        }
        else{
            SCREEN_TIMER_RESET;
            switch (sys.state)
            {
                case ack_waiting:
                        SCREEN_TIMER_RESET;
                        setRinging(&sys, 0);
                        HAL_TIM_Base_Start_IT(&KALMAN_TIMER);
                        HAL_TIM_Base_Start_IT(&SCREEN_TIMER);
                        sys.state = home;
                    break;
                case home:
                        sys.state = ringing;
                    break;
                case ringing:
                        sys.state = ack_waiting;
                    break;
                default: break;
            }
            beeb_beeb(&sys, 500, 100);
        }
    }
}


void HAL_RTC_AlarmAEventCallback(RTC_HandleTypeDef *hrtc){
    if(sys.isAlarmEnabled){
        sys.state = ringing;
        setRinging(&sys, 1);
        setScreenEable(&sys,1);
    }
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc){
    sum = 0;
    for(uint32_t i = 0; i<128; i++)
        sum += adcVals[i];
    sys.voltage = sum >> 7;
}

void max30102_turn_on(void){
    uint8_t tmp;
    max30102_init(&max30102, &hi2c1);

    /* Read part ID */
    uint8_t part_id = 0;
    max30102_read(&max30102, 0xFF, &part_id, 1);
    max_diag[0] = part_id;

    /* Software reset */
    tmp = 0x40;
    max30102_write(&max30102, 0x09, &tmp, 1);
    HAL_Delay(50);

    /* Clear FIFO */
    tmp = 0x00;
    max30102_write(&max30102, 0x04, &tmp, 1);
    max30102_write(&max30102, 0x05, &tmp, 1);
    max30102_write(&max30102, 0x06, &tmp, 1);

    /* FIFO config: no averaging, rollover ON, almost_full=15 */
    tmp = 0x1F;  /* bit4=1 is FIFO_ROLLOVER_EN — prevents deadlock */
    max30102_write(&max30102, 0x08, &tmp, 1);

    /* SPO2 config: ADC=8192nA, SR=100Hz, PW=16-bit/118us = 0x25
       Must be 16-bit — phone app AlgorithmBridge uses 2 bytes per channel */
    tmp = 0x25;
    max30102_write(&max30102, 0x0A, &tmp, 1);

    /* LED current: 5mA (0x19 = 25 * 0.2mA) */
    tmp = 0x19;
    max30102_write(&max30102, 0x0C, &tmp, 1);  /* IR */
    tmp = 0x19;
    max30102_write(&max30102, 0x0D, &tmp, 1);  /* RED */

    /* Set mode: SpO2 = 0x03 */
    tmp = 0x03;
    max30102_write(&max30102, 0x09, &tmp, 1);

    /* Readback diagnostics */
    max30102_read(&max30102, 0x09, &max_diag[1], 1);
    max30102_read(&max30102, 0x0A, &max_diag[2], 1);
    max30102_read(&max30102, 0x0C, &max_diag[3], 1);
    max30102_read(&max30102, 0x04, &max_diag[4], 1);

    max30102_status = 1;
}

void max30102_turn_off(void){
    HAL_GPIO_WritePin(MAX_EN_GPIO_Port, MAX_EN_Pin, GPIO_PIN_RESET);
}

void set_vib(int freq, int duration){
    HAL_TIM_PWM_Start(&VIBMOT_TIMER, TIM_CHANNEL_4);
    __HAL_TIM_SET_AUTORELOAD(&VIBMOT_TIMER, 5000);
    __HAL_TIM_SET_COMPARE(&VIBMOT_TIMER, TIM_CHANNEL_4, (int)map(freq, 260, 500, 2000, 5000));
    MHAL_Delay(duration);
    HAL_TIM_PWM_Stop(&VIBMOT_TIMER, TIM_CHANNEL_4);
    MHAL_Delay((int)(duration*0.3));
}

void set_tone(int freq, int duration){
    HAL_TIM_PWM_Start(&BUZZER_TIMER, TIM_CHANNEL_3);
    __HAL_TIM_SET_AUTORELOAD(&BUZZER_TIMER, 1000000/freq);
    __HAL_TIM_SET_COMPARE(&BUZZER_TIMER, TIM_CHANNEL_3, 1000000/freq/2);
    MHAL_Delay(duration);
    HAL_TIM_PWM_Stop(&BUZZER_TIMER, TIM_CHANNEL_3);
    MHAL_Delay((int)(duration*0.3));
}

void set_tone_vib(int freq, int duration){
    HAL_TIM_PWM_Start(&VIBMOT_TIMER, TIM_CHANNEL_4);
    __HAL_TIM_SET_AUTORELOAD(&VIBMOT_TIMER, 5000);
    __HAL_TIM_SET_COMPARE(&VIBMOT_TIMER, TIM_CHANNEL_4, (int)map(freq, 260, 500, 2000, 5000));
    HAL_TIM_PWM_Start(&BUZZER_TIMER, TIM_CHANNEL_3);
    __HAL_TIM_SET_AUTORELOAD(&BUZZER_TIMER, 1000000/freq);
    __HAL_TIM_SET_COMPARE(&BUZZER_TIMER, TIM_CHANNEL_3, 1000000/freq/2);
    MHAL_Delay(duration);
    HAL_TIM_PWM_Stop(&BUZZER_TIMER, TIM_CHANNEL_3);
    HAL_TIM_PWM_Stop(&VIBMOT_TIMER, TIM_CHANNEL_4);
    MHAL_Delay((int)(duration*0.3));
}

void beeb_beeb(System* sys, int freq, int duration){
    (void)sys; (void)freq; (void)duration;
    /* Buzzer/vibration disabled for debugging
    if(getSoundEnable(sys) && getVibEnable(sys))
        set_tone_vib(freq, duration);
    else if(getSoundEnable(sys) && (!getVibEnable(sys)))
        set_tone(freq, duration);
    else if((!getSoundEnable(sys)) && getVibEnable(sys))
        set_vib(freq, duration);
    */
}

void MHAL_Delay(uint32_t Delay){
    uint32_t start = sys_tick_ms;
    while ((sys_tick_ms - start) < Delay);
}

void Error_Handler(void)
{
    while(1);
}
