#include "scale_auto.h"

static int32_t iabs(int32_t v) { return v < 0 ? -v : v; }

void scale_auto_default_cfg(scale_auto_cfg_t *c)
{
    c->start_rise_cg = 200;      /* 2 g */
    c->depart_cg = 50;           /* 0.5 g */
    c->start_hold_ms = 300;
    c->start_flow_cg_s = 20;     /* 0.2 g/s */
    c->step_cg = 2000;           /* 20 g within the window = object placed */
    c->step_window_ms = 150;
    c->stop_flow_cg_s = 25;      /* 0.25 g/s, above the ~0.1 g/s flow noise on a still scale */
    c->stop_hold_ms = 3000;
}

void scale_auto_arm(scale_auto_t *a)
{
    a->state = SCALE_AUTO_ARMED;
    a->need_rebase = true;
    a->snap_valid = false;
    a->rising = false;
    a->departed = false;
    a->seen_flow = false;
    a->low = false;
}

uint32_t scale_auto_start_ms(const scale_auto_t *a) { return a->start_ms; }
uint32_t scale_auto_stop_ms(const scale_auto_t *a) { return a->stop_ms; }

void scale_auto_init(scale_auto_t *a, const scale_auto_cfg_t *cfg)
{
    a->cfg = *cfg;
    a->base_cg = 0;
    scale_auto_arm(a);
}

scale_auto_event_t scale_auto_push(scale_auto_t *a, uint32_t now_ms, int32_t net_cg,
                                   int32_t flow_cg_s, bool stable)
{
    const scale_auto_cfg_t *c = &a->cfg;

    if (a->state == SCALE_AUTO_DONE) return SCALE_AUTO_EVENT_NONE;

    if (a->state == SCALE_AUTO_RUNNING) {
        int32_t af = iabs(flow_cg_s);
        if (af >= c->stop_flow_cg_s) {
            a->seen_flow = true;
            a->low = false;
        } else if (a->seen_flow) {
            if (!a->low) { a->low = true; a->low_since_ms = now_ms; }
            if ((uint32_t)(now_ms - a->low_since_ms) >= c->stop_hold_ms) {
                a->state = SCALE_AUTO_DONE;
                a->stop_ms = a->low_since_ms;
                return SCALE_AUTO_EVENT_STOP;
            }
        }
        return SCALE_AUTO_EVENT_NONE;
    }

    /* ARMED: look for an object-placement step against a snapshot taken every step_window_ms */
    if (!a->snap_valid || (uint32_t)(now_ms - a->snap_ms) >= c->step_window_ms) {
        if (a->snap_valid && iabs(net_cg - a->snap_w) >= c->step_cg) {
            a->need_rebase = true;
            a->rising = false;
            a->departed = false;
        }
        a->snap_w = net_cg;
        a->snap_ms = now_ms;
        a->snap_valid = true;
    }

    /* Learn the baseline only while the scale is stable and not flowing. */
    if (stable && iabs(flow_cg_s) < c->start_flow_cg_s / 2) {
        a->base_cg = net_cg;
        a->need_rebase = false;
        a->rising = false;
        a->departed = false;
        return SCALE_AUTO_EVENT_NONE;
    }
    if (a->need_rebase) return SCALE_AUTO_EVENT_NONE;

    if (net_cg - a->base_cg >= c->depart_cg) {
        if (!a->departed) { a->departed = true; a->depart_ms = now_ms; }
    } else {
        a->departed = false;
    }

    if (net_cg - a->base_cg >= c->start_rise_cg) {
        if (!a->rising) { a->rising = true; a->rise_since_ms = now_ms; }
        if ((uint32_t)(now_ms - a->rise_since_ms) >= c->start_hold_ms && flow_cg_s >= c->start_flow_cg_s) {
            a->state = SCALE_AUTO_RUNNING;
            a->start_ms = a->departed ? a->depart_ms : a->rise_since_ms;
            a->seen_flow = true;
            a->low = false;
            return SCALE_AUTO_EVENT_START;
        }
    } else {
        a->rising = false;
    }
    return SCALE_AUTO_EVENT_NONE;
}
