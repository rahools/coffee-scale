#pragma once
/* Two-point calibration driven by two buttons (screens in scale_ui):
 *   EMPTY      "clear the scale"      B short: capture zero          B long: cancel
 *   CAPTURING  hold still, averages raw counts (skips the settling samples, rejects motion)
 *   SELECT     "place 500 g"          A short: next mass (100/200/500/1000 g)   B short: capture   B long: cancel
 *   DONE/FAILED
 * Feed every raw reading to scale_calib_sample(). */
#include <stdint.h>
#include <stdbool.h>
#include "scale_units.h"
#include "scale_button.h"

typedef enum {
    SCALE_CAL_IDLE = 0, SCALE_CAL_EMPTY, SCALE_CAL_CAPTURE_ZERO, SCALE_CAL_SELECT_MASS,
    SCALE_CAL_CAPTURE_MASS, SCALE_CAL_DONE, SCALE_CAL_FAILED
} scale_calib_state_t;

#define SCALE_CAL_SETTLE_SAMPLES   40     /* 0.5 s at 80 Hz */
#define SCALE_CAL_AVG_SAMPLES      160    /* 2 s */
#define SCALE_CAL_MAX_P2P_COUNTS   5000   /* more than this inside one capture means the scale moved */
#define SCALE_CAL_MIN_CPK          50000
#define SCALE_CAL_MAX_CPK          3000000

typedef struct {
    scale_calib_state_t state;
    uint8_t  mass_idx;
    uint32_t n;                 /* samples seen in this capture */
    int64_t  sum;
    int32_t  lo, hi;
    int32_t  zero_raw;
    scale_cal_t result;
    uint8_t  restarts;          /* capture restarts caused by motion */
} scale_calib_t;

extern const int32_t scale_calib_masses_g[4];

void scale_calib_start(scale_calib_t *c);
void scale_calib_cancel(scale_calib_t *c);
/* btn: 0 = A, 1 = B. Returns true once when the flow ends (DONE, FAILED or cancelled). */
bool scale_calib_event(scale_calib_t *c, int btn, scale_btn_event_t ev);
void scale_calib_sample(scale_calib_t *c, int32_t raw);
int32_t scale_calib_mass_g(const scale_calib_t *c);
int scale_calib_progress_pct(const scale_calib_t *c);   /* capture progress, 0..100 */
