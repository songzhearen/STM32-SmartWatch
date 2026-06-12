#include "system.h"
#include "max30102_for_stm32_hal.h"
#include "health_algo.h"

// Packet keys
const static uint8_t connection_key[19]				= {0xb6, 0x91, 0xdf, 0x92 ,0x9a ,0x92 ,0x90 ,0x8d ,0x86 ,0xdf ,0x90 ,0x99 ,0xdf ,0x92 ,0x86 ,0xdf ,0x9e ,0x88 ,0x8d};
const static uint8_t system_heartbeat_key[19]	= {0x96, 0x87, 0x9e ,0xd1 ,0xab ,0x97 ,0x9a ,0xdf ,0x93 ,0x90 ,0x8c ,0x8b ,0xdf ,0x97 ,0x9a ,0x9e ,0x8d ,0x8b ,0xd1};

uint32_t __masks = RTC_ALARMMASK_NONE;
	
System sys_init(){
	System sys;

	sys.pedometer = 0;
	sys.pace_size = 0.00006;
	
	sys.voltage = 0;
	sys.battery = 0;
	
	sys.heart_beat = 0;
	sys.SpO2 = 0;
	
	sys.isAlarmEnabled = 0;
	
	sys.flags = 0;
	sys.flags = (0 << ISCONNECTED_MASK) 	|
							(0 << ISRINING_MASK)			| 
							(0 << ISSHRREACHED_MASK)	| 
							(0 << SCREENFLAG_MASK)		| 
							(1 << SCREENENABLED_MASK)	|
							(0 << PEDFLAG_MASK)				| 
							(1 << VIBENENABLED_MASK)	| 
							(1 << SOUNDENABLED_MASK);
	
	sys.display_collibration_x = 2;
	sys.display_collibration_y = -2;

	sys.debug_ir = 0;
	sys.debug_red = 0;
	
	sys.state = hello;
	
	sprintf(sys.user_name, "Salman");
	sys.name_xpos = 40;
	
	sys.ack = 0;
	
	return sys;
}

// Get Flags
uint8_t getConnected(System* sys){
	return (sys->flags >> ISCONNECTED_MASK) & 0x01;
}

uint8_t getRinging(System* sys){
	return (sys->flags >> ISRINING_MASK) & 0x01;
}

uint8_t getSHRreached(System* sys){
	return (sys->flags >> ISSHRREACHED_MASK) & 0x01;
}

uint8_t getScreenFlag(System* sys){
	return (sys->flags >> SCREENFLAG_MASK) & 0x01;
}

uint8_t getScreenEable(System* sys){
	return (sys->flags >> SCREENENABLED_MASK) & 0x01;
}

uint8_t getPedFlag(System* sys){
	return (sys->flags >> PEDFLAG_MASK) & 0x01;
}

uint8_t getVibEnable(System* sys){
	return (sys->flags >> VIBENENABLED_MASK) & 0x01;
}

uint8_t getSoundEnable(System* sys){
	return (sys->flags >> SOUNDENABLED_MASK) & 0x01;
} 

// SetFlags
void setConnected(System* sys, uint8_t state){
	sys->flags = state ? (sys->flags | (1 << ISCONNECTED_MASK)) : (sys->flags & ~(1<<ISCONNECTED_MASK));
}

void setRinging(System* sys, uint8_t state){
	sys->flags = state ? (sys->flags | (1 << ISRINING_MASK)) : (sys->flags & ~(1<<ISRINING_MASK));
}

void setSHRreached(System* sys, uint8_t state){
	sys->flags = state ? (sys->flags | (1 << ISSHRREACHED_MASK)) : (sys->flags & ~(1<<ISSHRREACHED_MASK));
}

void setScreenFlag(System* sys, uint8_t state){
	sys->flags = state ? (sys->flags | (1 << SCREENFLAG_MASK)) : (sys->flags & ~(1<<SCREENFLAG_MASK));
}

void setScreenEable(System* sys, uint8_t state){
	sys->flags = state ? (sys->flags | (1 << SCREENENABLED_MASK)) : (sys->flags & ~(1<<SCREENENABLED_MASK));
}

void setPedFlag(System* sys, uint8_t state){
	sys->flags = state ? (sys->flags | (1 << PEDFLAG_MASK)) : (sys->flags & ~(1<<PEDFLAG_MASK));
}

void setVibEnable(System* sys, uint8_t state){
	sys->flags = state ? (sys->flags | (1 << VIBENENABLED_MASK)) : (sys->flags & ~(1<<VIBENENABLED_MASK));
}

void setSoundEnable(System* sys, uint8_t state){
	sys->flags = state ? (sys->flags | (1 << SOUNDENABLED_MASK)) : (sys->flags & ~(1<<SOUNDENABLED_MASK));
}

// Main functions ---------------------------------------------------------

void RxParser(System* sys){
	
	// Copy buffer to prevent it from changes while parsing
	uint8_t RxBuffer[RX_BUFFER_SIZE];
	memcpy(RxBuffer, sys->RxBuffer, RX_BUFFER_SIZE);
	
	// Extracting packet type
	uint8_t packet_type = RxBuffer[0];
	
	// Validation
	if(packet_type == RxBuffer[20]){
		
		// Parsing
		switch (packet_type)
    {
    	case 0xA0:
					/* Auto-accept connection */
					setConnected(sys, 1);
					setSHRreached(sys, 1);
					setScreenEable(sys, 1);
    		break;
    	case 0xB1:
					for(int i=0; i<18; i++){
						sys->user_name[i] = RxBuffer[i+1];
					}
					sys->name_xpos = RxBuffer[19];
					sys->state = hello;
					setScreenEable(sys, 1);
    		break;
			case 0xC2:
					sys->Date.Year	= RxBuffer[1];
					sys->Date.Month	= RxBuffer[2];
					sys->Date.Date	= RxBuffer[3];
					HAL_RTC_SetDate(&hrtc, &sys->Date, RTC_FORMAT_BIN);
					
					sys->Time.Hours		= RxBuffer[4];
					sys->Time.Minutes	= RxBuffer[5];
					sys->Time.Seconds	= RxBuffer[6];
					HAL_RTC_SetTime(&hrtc, &sys->Time, RTC_FORMAT_BIN);
			
					sys->pace_size	= RxBuffer[9]/(double)100000.0;
    		break;
			case 0xD3:
					if(RxBuffer[1] == 250){
						// Cancel alarm
						sys->isAlarmEnabled = 0;
					}
					else{
						// Set alarm
						sys->isAlarmEnabled = 1;
						__masks = RTC_ALARMMASK_NONE;
				
						if(RxBuffer[8])
							__masks |= RTC_ALARMMASK_DATEWEEKDAY;
						if(RxBuffer[9])
							__masks |= RTC_ALARMMASK_HOURS;
						if(RxBuffer[10])
							__masks |= RTC_ALARMMASK_MINUTES;
						if(RxBuffer[11])
							__masks |= RTC_ALARMMASK_SECONDS;
						
						setAlarm(RxBuffer[4], RxBuffer[5], RxBuffer[6], RxBuffer[7], __masks);
					}
    		break;
			case 0xE4:
					sys->SpO2 = RxBuffer[1] + RxBuffer[2]/10.0;
					sys->heart_beat = RxBuffer[3];
    		break;
			case 0xF5:
					/* Heartbeat received - refresh connection status */
					setSHRreached(sys, 1);
					setConnected(sys, 1);
    		break;
    }
	}
}

/* Lightweight 21-byte status frame — battery, pedometer, ack only.
   Used for periodic keep-alive; no PPG payload. */
void TxStatus(System* sys){
	uint8_t buf[21];
	buf[0] = 0xA0;
	buf[1] = sys->battery;
	buf[2] = (uint8_t)((sys->pedometer & 0xFF00) >> 8);
	buf[3] = (uint8_t)((sys->pedometer & 0x00FF) >> 0);
	buf[4] = sys->ack;
	memset(&buf[5], 0, 15);
	buf[20] = 0xA0;
	rawXFer(buf, 21);
}

extern volatile uint8_t max30102_status;
extern max30102_t max30102;

void sendHealthPacket(System* sys){
	uint8_t packet[21];
	uint32_t ir_min = 0, ir_max = 0;
	memset(packet, 0, 21);
	packet[0] = 0xE4;
	packet[1] = (uint8_t)sys->SpO2;
	packet[2] = (uint8_t)((sys->SpO2 - (int)sys->SpO2) * 10);
	packet[3] = sys->heart_beat;
	packet[4] = max30102_status;
	packet[5] = max30102._num_samples;
	if (max30102._num_samples > 0) {
		uint32_t last_ir = max30102._ir_samples[max30102._num_samples - 1];
		uint32_t last_red = max30102._red_samples[max30102._num_samples - 1];
		packet[6] = (last_ir >> 16) & 0xFF;
		packet[7] = (last_ir >> 8) & 0xFF;
		packet[8] = last_ir & 0xFF;
		packet[9] = (last_red >> 16) & 0xFF;
		packet[10] = (last_red >> 8) & 0xFF;
		packet[11] = last_red & 0xFF;
		/* IR signal range in last FIFO batch */
		ir_min = max30102._ir_samples[0];
		ir_max = max30102._ir_samples[0];
		for (int si = 1; si < max30102._num_samples; si++) {
			if (max30102._ir_samples[si] < ir_min) ir_min = max30102._ir_samples[si];
			if (max30102._ir_samples[si] > ir_max) ir_max = max30102._ir_samples[si];
		}
	}
	/* Byte 12: peak_count, 13-14: last peak interval (samples) */
	packet[12] = health_algo_get_peak_count();
	{
		uint16_t interval = health_algo_get_last_interval();
		packet[13] = (interval >> 8) & 0xFF;
		packet[14] = interval & 0xFF;
	}
	/* Bytes 15-17: IR min (3 bytes), 18-19: IR max (high 2 bytes) */
	packet[15] = (ir_min >> 16) & 0xFF;
	packet[16] = (ir_min >> 8) & 0xFF;
	packet[17] = ir_min & 0xFF;
	packet[18] = (ir_max >> 16) & 0xFF;
	packet[19] = (ir_max >> 8) & 0xFF;
	packet[20] = 0xE4;
	rawXFer(packet, 21);
}

void setAlarm(uint8_t Hours, uint8_t Minutes, uint8_t Seconds, uint8_t weekday, uint32_t masks){
	RTC_AlarmTypeDef sAlarm = {0};
	sAlarm.AlarmTime.Hours = Hours;
	sAlarm.AlarmTime.Minutes = Minutes;
	sAlarm.AlarmTime.Seconds = Seconds;
	sAlarm.AlarmTime.SubSeconds = 0;
	sAlarm.AlarmTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
	sAlarm.AlarmTime.StoreOperation = RTC_STOREOPERATION_RESET;
	sAlarm.AlarmMask = masks;
	sAlarm.AlarmSubSecondMask = RTC_ALARMSUBSECONDMASK_ALL;
	sAlarm.AlarmDateWeekDaySel = RTC_ALARMDATEWEEKDAYSEL_WEEKDAY;
	sAlarm.AlarmDateWeekDay = weekday;
	sAlarm.Alarm = RTC_ALARM_A;
	HAL_RTC_SetAlarm_IT(&hrtc, &sAlarm, RTC_FORMAT_BIN);
}

float map(uint16_t x, uint16_t in_min, uint16_t in_max, uint16_t out_min, uint16_t out_max){
	return (x - in_min) * (out_max - out_min) / (float)(in_max - in_min) + out_min;
}
