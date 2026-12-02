#pragma once
/* Auto-start / auto-stop detection for the brew timer.
 *
 * Start: net weight rises start_rise_cg above a stable baseline, the rise lasts start_hold_ms and
 *        flow is at least start_flow_cg_s. A bump (rise that falls back) never satisfies the hold.
 * Step:  a jump of step_cg inside step_window_ms is an object being placed or removed (kettle, cup);
 *        it is ignored and the baseline is re-learned once the scale is stable again.
 * The START event is back-dated: scale_auto_start_ms() returns when the weight first left the baseline.
 * Stop:  after flow has been seen, |flow| below stop_flow_cg_s for stop_hold_ms. */
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    int32_t  start_rise_cg;
    int32_t  depart_cg;          /* weight above baseline that marks the true start of the pour */
    uint32_t start_hold_ms;
    int32_t  start_flow_cg_s;
    int32_t  step_cg;
    uint32_t step_window_ms;
    int32_t  stop_flow_cg_s;
    uint32_t stop_hold_ms;
} scale_auto_cfg_t;

typedef enum { SCALE_AUTO_ARMED = 0, SCALE_AUTO_RUNNING, SCALE_AUTO_DONE } scale_auto_state_t;
typedef enum { SCALE_AUTO_EVENT_NONE = 0, SCALE_AUTO_EVENT_START, SCALE_AUTO_EVENT_STOP } scale_auto_event_t;

typedef struct {
    scale_auto_cfg_t cfg;
    scale_auto_state_t state;
    bool     need_rebase;
    int32_t  base_cg;
    int32_t  snap_w;
    uint32_t snap_ms;
    bool     snap_valid;
    uint32_t rise_since_ms;
    bool     rising;
    uint32_t depart_ms;
    bool     departed;
    uint32_t start_ms;
    uint32_t stop_ms;
    bool     seen_flow;
    uint32_t low_since_ms;
    bool     low;
} scale_auto_t;

void scale_auto_default_cfg(scale_auto_cfg_t *cfg);
void scale_auto_init(scale_auto_t *a, const scale_auto_cfg_t *cfg);
uint32_t scale_auto_start_ms(const scale_auto_t *a);   /* valid after a START event */
uint32_t scale_auto_stop_ms(const scale_auto_t *a);    /* valid after a STOP event: when the flow actually ended */
void scale_auto_arm(scale_auto_t *a);   /* back to ARMED, baseline re-learned */
scale_auto_event_t scale_auto_push(scale_auto_t *a, uint32_t now_ms, int32_t net_cg,
                                   int32_t flow_cg_s, bool stable);
