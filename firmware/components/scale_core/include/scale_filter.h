#pragma once
/* Filter stages: median -> adaptive smoothing -> display hysteresis. All weights in int32 centigrams. */
#include <stdint.h>
#include <stdbool.h>

/* ---- Median of the last n samples (n odd, 1..9) ---- */
#define SCALE_MEDIAN_MAX 9
typedef struct {
    int32_t buf[SCALE_MEDIAN_MAX];
    uint8_t n, count, idx;
} scale_median_t;

void    scale_median_init(scale_median_t *m, uint8_t n);   /* even n is reduced by one, clamped to 1..9 */
int32_t scale_median_push(scale_median_t *m, int32_t x);   /* median of what has arrived so far, up to n samples */

/* ---- Adaptive exponential smoothing ----
 * y += (x - y) * k/256, where k slides from slow_k (small errors, heavy smoothing)
 * to fast_k (error >= step_cg, follow quickly). */
typedef struct {
    int32_t slow_k;   /* 1..256 */
    int32_t fast_k;   /* slow_k..256 */
    int32_t dead_cg;  /* errors below this (about 3x the noise rms) use slow_k only */
    int32_t step_cg;  /* error at which k reaches fast_k; > dead_cg */
} scale_smooth_cfg_t;

typedef struct {
    scale_smooth_cfg_t cfg;
    int64_t y256;     /* state in 1/256 cg */
    bool    init;
} scale_smooth_t;

void    scale_smooth_init(scale_smooth_t *s, const scale_smooth_cfg_t *cfg);
int32_t scale_smooth_push(scale_smooth_t *s, int32_t x);   /* returns rounded cg */
void    scale_smooth_reset(scale_smooth_t *s);

/* ---- Display hysteresis ----
 * Shows multiples of step_cg (10 = 0.1 g). The shown value moves only when the input is more than
 * step/2 + hyst_cg away from it, so a value sitting near a rounding boundary does not flicker. */
typedef struct {
    int32_t step_cg;
    int32_t hyst_cg;
    int32_t shown_cg;
    bool    init;
} scale_display_t;

void    scale_display_init(scale_display_t *d, int32_t step_cg, int32_t hyst_cg);
int32_t scale_display_push(scale_display_t *d, int32_t y_cg);
