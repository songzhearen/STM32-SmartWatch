#include "health_algo.h"
#include <string.h>

/* STM32F103 has no FPU — all math is integer to avoid soft-float overhead */
#define SAMPLE_RATE     100
#define BUF_SIZE        256      /* power of 2, ~2.5s of data */
#define DC_ALPHA        128      /* EMA alpha = 1/128, tau ≈ 1.3s */
#define MIN_HR          40
#define MAX_HR          200
#define MIN_PEAK_DIST   ((SAMPLE_RATE * 60) / MAX_HR)  /* 30 */
#define MAX_PEAK_DIST   ((SAMPLE_RATE * 60) / MIN_HR)  /* 150 */

/* Finger detection */
#define FINGER_DC_THRESHOLD  3000    /* IR DC must be above this */
#define FINGER_LOSE_COUNT    100     /* 1s @100Hz before declaring finger lost */
#define MIN_AC_ENV           50      /* minimum AC envelope for valid PPG */
#define HR_TIMEOUT_SAMPLES   300     /* 3s without peak → clear HR */

/* SpO2 clamp: healthy range */
#define SPO2_MIN  9400    /* 94% in hundredths */
#define SPO2_MAX  10000   /* 100% in hundredths */

/* Circular sample buffer (16-bit, matches sensor config) */
static uint16_t ir_buf[BUF_SIZE];
static uint16_t red_buf[BUF_SIZE];
static uint16_t buf_idx;
static uint16_t buf_count;

/* DC tracking — EMA, all integer */
static int32_t ir_dc;
static int32_t red_dc;

/* AC amplitude tracking (envelope) */
static int32_t ir_ac_env;       /* peak AC amplitude, decays slowly */

/* Zero-crossing peak detection */
static int32_t ir_ac_prev;
static uint16_t last_peak_pos;
static uint16_t peak_count;
static uint16_t peak_intervals[8];
static uint8_t  intv_idx;

/* Outputs */
static uint8_t  current_hr;
static uint8_t  current_spo2;    /* integer, 0–100 */

/* Signal quality / finger presence */
static uint32_t sample_count;
static uint32_t last_peak_sample;
static uint8_t  finger_present;
static uint16_t no_finger_count;

/* ---- helpers ---- */

static uint16_t dist_ring(uint16_t a, uint16_t b)
{
    if (a >= b) return a - b;
    return BUF_SIZE + a - b;
}

/* Integer sqrt (Newton's method) */
static uint32_t isqrt(uint32_t v)
{
    uint32_t x = v, y = 1;
    uint8_t i;
    if (v == 0) return 0;
    for (i = 0; i < 12 && x > y; i++) {
        x = (x + y) / 2;
        y = v / x;
    }
    return x;
}

void health_algo_init(void)
{
    memset(ir_buf, 0, sizeof(ir_buf));
    memset(red_buf, 0, sizeof(red_buf));
    buf_idx = 0;
    buf_count = 0;
    ir_dc = 0;
    red_dc = 0;
    ir_ac_env = 0;
    ir_ac_prev = 0;
    last_peak_pos = 0;
    peak_count = 0;
    memset(peak_intervals, 0, sizeof(peak_intervals));
    intv_idx = 0;
    current_hr = 0;
    current_spo2 = 0;
    sample_count = 0;
    last_peak_sample = 0;
    finger_present = 0;
    no_finger_count = 0;
}

/* Feed one (ir, red) sample pair.  Both are 16-bit (0–65535). */
void health_algo_feed(uint32_t ir, uint32_t red)
{
    uint16_t ir16 = (uint16_t)(ir & 0xFFFF);
    uint16_t red16 = (uint16_t)(red & 0xFFFF);
    uint8_t local_finger;

    sample_count++;

    /* Store in circular buffer */
    ir_buf[buf_idx] = ir16;
    red_buf[buf_idx] = red16;
    buf_idx = (buf_idx + 1) & (BUF_SIZE - 1);
    if (buf_count < BUF_SIZE) buf_count++;

    /* ---- DC tracking (EMA, integer) ---- */
    ir_dc  = ir_dc  + ((int32_t)ir16  - ir_dc)  / DC_ALPHA;
    red_dc = red_dc + ((int32_t)red16 - red_dc) / DC_ALPHA;

    /* ---- AC signal (remove DC) ---- */
    int32_t ir_ac = (int32_t)ir16 - ir_dc;

    /* Envelope tracker — slow decay */
    if (ir_ac < 0) ir_ac = -ir_ac;  /* absolute value */
    if (ir_ac > ir_ac_env)
        ir_ac_env = ir_ac;
    else
        ir_ac_env = ir_ac_env - (ir_ac_env >> 8);  /* decay by 1/256 each sample */

    /* ---- Finger detection (hysteresis) ---- */
    if (ir_dc < FINGER_DC_THRESHOLD) {
        if (no_finger_count < 65535) no_finger_count++;
        if (no_finger_count >= FINGER_LOSE_COUNT) {
            finger_present = 0;
            current_hr = 0;
            current_spo2 = 0;
        }
    } else {
        no_finger_count = 0;
        finger_present = 1;
    }
    local_finger = finger_present;

    /* ---- HR timeout: clear if no peak for too long ---- */
    if (local_finger && (sample_count - last_peak_sample) > HR_TIMEOUT_SAMPLES) {
        current_hr = 0;
    }

    /* ---- Peak detection via zero-crossing ---- */
    if (local_finger && ir_ac_env >= MIN_AC_ENV) {
        uint16_t newest = (buf_idx == 0) ? BUF_SIZE - 1 : buf_idx - 1;
        int32_t ir_ac_signed = (int32_t)ir_buf[newest] - ir_dc;

        /* Positive zero-crossing: ir_ac_prev < 0 and ir_ac_signed >= 0 */
        if (ir_ac_prev < 0 && ir_ac_signed >= 0) {
            uint16_t dist = dist_ring(newest, last_peak_pos);
            if (dist >= MIN_PEAK_DIST && dist <= MAX_PEAK_DIST) {
                peak_intervals[intv_idx & 7] = dist;
                intv_idx++;
                peak_count++;
                last_peak_pos = newest;
                last_peak_sample = sample_count;

                /* Compute HR from average of last N intervals */
                if (intv_idx >= 3) {
                    uint8_t n = (intv_idx < 8) ? intv_idx : 8;
                    uint32_t sum = 0;
                    uint8_t i;
                    for (i = 0; i < n; i++) sum += peak_intervals[i];
                    uint16_t avg = (uint16_t)((sum + n/2) / n);  /* rounded */
                    if (avg > 0) {
                        uint16_t hr = (uint16_t)((uint32_t)SAMPLE_RATE * 60 / avg);
                        if (hr >= MIN_HR && hr <= MAX_HR)
                            current_hr = (uint8_t)hr;
                    }
                }
            }
        }
        ir_ac_prev = ir_ac_signed;
    }

    /* ---- SpO2: compute every 100 samples (1 second) ---- */
    if (buf_count >= 100 && (buf_idx & 0x7F) == 0) {
        int32_t ir_sum = 0, red_sum = 0;
        int32_t ir_var = 0, red_var = 0;
        uint16_t i, n = (buf_count < BUF_SIZE) ? buf_count : BUF_SIZE;

        for (i = 0; i < n; i++) {
            ir_sum  += (int32_t)ir_buf[i];
            red_sum += (int32_t)red_buf[i];
        }
        int32_t ir_mean  = ir_sum / n;
        int32_t red_mean = red_sum / n;

        /* Use same DC threshold as finger detection */
        if (ir_mean < FINGER_DC_THRESHOLD || red_mean < FINGER_DC_THRESHOLD) return;

        for (i = 0; i < n; i++) {
            int32_t d;
            d = (int32_t)ir_buf[i] - ir_mean;  ir_var  += d * d;
            d = (int32_t)red_buf[i] - red_mean; red_var += d * d;
        }

        /* AC = sqrt(variance / n), DC = mean */
        uint32_t ir_ac_rms  = isqrt((uint32_t)(ir_var / n));
        uint32_t red_ac_rms = isqrt((uint32_t)(red_var / n));

        if (ir_ac_rms < 5 || red_ac_rms < 5) return;

        /* R = (AC_red / DC_red) / (AC_ir / DC_ir)   scaled by 10000 */
        int32_t R_scaled = (int32_t)((int64_t)red_ac_rms * (int64_t)ir_mean * 10000LL /
                                     ((int64_t)ir_ac_rms * (int64_t)red_mean));

        /* SpO2 = 110 - 25 * R   scaled to hundredths */
        /* spo2_hundredths = 11000 - 25 * R_scaled / 100 */
        int32_t spo2_val = 11000 - (25 * R_scaled) / 100;

        if (spo2_val < SPO2_MIN) spo2_val = SPO2_MIN;
        if (spo2_val > SPO2_MAX) spo2_val = SPO2_MAX;
        current_spo2 = (uint8_t)((spo2_val + 50) / 100);  /* rounded */
    }
}

uint8_t health_algo_get_hr(void)
{
    return current_hr;
}

float health_algo_get_spo2(void)
{
    return (float)current_spo2;
}

uint8_t health_algo_get_peak_count(void)
{
    return peak_count;
}

uint16_t health_algo_get_last_interval(void)
{
    if (intv_idx == 0) return 0;
    return peak_intervals[(intv_idx - 1) & 7];
}

uint8_t health_algo_finger_present(void)
{
    return finger_present;
}
