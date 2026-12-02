#pragma once
/* Battery gauge for one 18650 (protected, 3.0-4.2 V). Voltage -> percent by lookup table, averaged,
 * with low and critical flags that have hysteresis.
 * The LUT is a typical light-load Li-ion curve: verify against the real cell in M3 (soak test). */
#include <stdint.h>
#include <stdbool.h>

#define SCALE_BATT_AVG_MAX 16

/* Cell voltage from the ADC pin reading in mV, for the divider on A0 (ratio_num/ratio_den = Vcell/Vpin; 2/1 for 2 equal resistors). */
int32_t scale_batt_mv_from_pin(int32_t pin_mv, int32_t ratio_num, int32_t ratio_den);
int32_t scale_batt_percent(int32_t cell_mv);   /* 0..100 */

typedef struct {
    int32_t buf[SCALE_BATT_AVG_MAX];
    uint8_t n, count, idx;
    bool low, critical;
    int32_t avg_mv;
} scale_batt_t;

void scale_batt_init(scale_batt_t *b, uint8_t avg_n);
/* Push one cell-voltage reading; returns averaged mV. Updates .low (<= 15 %, clears > 20 %) and
 * .critical (<= 3300 mV, clears > 3400 mV): critical means shut down before the cell protection trips at ~2.5 V. */
int32_t scale_batt_push(scale_batt_t *b, int32_t cell_mv);
