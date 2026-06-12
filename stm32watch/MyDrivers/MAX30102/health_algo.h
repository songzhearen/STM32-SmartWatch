#ifndef __HEALTH_ALGO_H
#define __HEALTH_ALGO_H

#include <stdint.h>

void health_algo_init(void);
void health_algo_feed(uint32_t ir, uint32_t red);
uint8_t health_algo_get_hr(void);
float health_algo_get_spo2(void);
uint8_t health_algo_get_peak_count(void);
uint16_t health_algo_get_last_interval(void);
uint8_t health_algo_finger_present(void);

#endif /* __HEALTH_ALGO_H */
