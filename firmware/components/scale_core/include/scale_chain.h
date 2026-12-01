#pragma once
/* The whole signal chain, fed one converted sample (gross centigrams) at a time at ~80 Hz.
 *   gross -> median -> adaptive smoothing -> tare -> {display hysteresis, stability, flow, auto-start/stop} */
#include "scale_filter.h"
#include "scale_stable.h"
#include "scale_flow.h"
#include "scale_auto.h"

typedef struct {
    uint8_t median_n;
    scale_smooth_cfg_t smooth;
    int32_t display_step_cg, display_hyst_cg;
    int32_t zero_snap_cg; /* stable and |net| <= this shows 0.0 */
    int32_t rest_k;     /* 1..256: extra smoothing (k/256 per sample) on the display input while stable */
    uint8_t stable_n;  int32_t stable_band_cg;
    int32_t zt_band_cg; uint32_t zt_interval_ms;
    uint8_t flow_points; uint32_t flow_dt_ms;
    scale_auto_cfg_t auto_cfg;
} scale_chain_cfg_t;

typedef struct {
    int32_t gross_cg;   /* smoothed, before tare */
    int32_t net_cg;     /* smoothed, after tare */
    int32_t shown_cg;   /* what the display shows (0.1 g steps) */
    int32_t flow_cg_s;
    bool    stable;
    scale_auto_event_t event;
} scale_chain_out_t;

typedef struct {
    scale_chain_cfg_t cfg;
    scale_median_t median;
    scale_smooth_t smooth;
    scale_display_t display;
    scale_stable_t stable;
    scale_tare_t tare;
    scale_flow_t flow;
    scale_auto_t autod;
    int64_t rest256;    /* rest average, 1/256 cg */
    bool    rest_init;
    bool auto_enabled;
} scale_chain_t;

void scale_chain_default_cfg(scale_chain_cfg_t *cfg);
void scale_chain_init(scale_chain_t *c, const scale_chain_cfg_t *cfg);
scale_chain_out_t scale_chain_push(scale_chain_t *c, uint32_t now_ms, int32_t gross_cg);
void scale_chain_tare(scale_chain_t *c);                 /* zero at the current smoothed weight */
void scale_chain_auto_arm(scale_chain_t *c, bool on);    /* enable/re-arm auto-start/stop */
