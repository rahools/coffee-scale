#pragma once
/* Stability detection, tare and zero tracking. Weights in int32 centigrams, time in ms. */
#include <stdint.h>
#include <stdbool.h>

/* ---- Stability: true when the last n samples span <= band_cg ---- */
#define SCALE_STABLE_MAX 32
typedef struct {
    int32_t buf[SCALE_STABLE_MAX];
    uint8_t n, count, idx;
    int32_t band_cg;
} scale_stable_t;

void scale_stable_init(scale_stable_t *s, uint8_t n, int32_t band_cg);
bool scale_stable_push(scale_stable_t *s, int32_t x);   /* returns current stability */
void scale_stable_reset(scale_stable_t *s);

/* ---- Tare + zero tracking ---- */
typedef struct {
    int32_t  tare_cg;          /* subtracted from gross */
    int32_t  zt_band_cg;       /* only track when |net| <= this */
    uint32_t zt_interval_ms;   /* hold time before each 1 cg nudge */
    uint32_t zt_since_ms;
} scale_tare_t;

void    scale_tare_init(scale_tare_t *t, int32_t zt_band_cg, uint32_t zt_interval_ms);
int32_t scale_tare_net(const scale_tare_t *t, int32_t gross_cg);
void    scale_tare_set(scale_tare_t *t, int32_t gross_cg);       /* tare: net becomes 0 */
/* Call every sample. Nudges tare by 1 cg toward the load when the scale has been stable
 * near zero for zt_interval_ms. Bounded rate: 1 cg per interval. */
void    scale_zero_track(scale_tare_t *t, int32_t gross_cg, bool stable, uint32_t now_ms);
