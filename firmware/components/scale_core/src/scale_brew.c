#include "scale_brew.h"

#define LOG_INTERVAL_START_MS 500
#define DOSE_MIN_CG 500

void scale_brew_reset(scale_brew_t *b)
{
    b->state = SCALE_BREW_IDLE;
    b->running_since_ms = 0;
    b->accumulated_ms = 0;
    b->dose_cg = 0;
    b->last_net_cg = 0;
    b->peak_flow_cg_s = 0;
    b->log_n = 0;
    b->log_interval_ms = LOG_INTERVAL_START_MS;
    b->last_log_ms = 0;
    b->log_any = false;
}

void scale_brew_init(scale_brew_t *b)
{
    b->mode = SCALE_MODE_WEIGH;
    scale_brew_reset(b);
}

void scale_brew_set_mode(scale_brew_t *b, scale_mode_t mode)
{
    b->mode = mode;
    scale_brew_reset(b);
}

scale_mode_t scale_brew_next_mode(scale_brew_t *b)
{
    scale_brew_set_mode(b, (scale_mode_t)((b->mode + 1) % SCALE_MODE_COUNT));
    return b->mode;
}

scale_act_t scale_brew_press_a(scale_brew_t *b, uint32_t now_ms, int32_t net_cg)
{
    if (b->mode == SCALE_MODE_WEIGH) return SCALE_ACT_TARE;
    switch (b->state) {
    case SCALE_BREW_IDLE:
        if (b->mode == SCALE_MODE_ESPRESSO && net_cg >= DOSE_MIN_CG) b->dose_cg = net_cg;
        b->state = SCALE_BREW_ARMED;
        return SCALE_ACT_TARE;
    case SCALE_BREW_ARMED:
    case SCALE_BREW_STOPPED:
        b->state = SCALE_BREW_RUNNING;
        b->running_since_ms = now_ms;
        return SCALE_ACT_NONE;
    case SCALE_BREW_RUNNING:
        b->accumulated_ms += (uint32_t)(now_ms - b->running_since_ms);
        b->state = SCALE_BREW_STOPPED;
        return SCALE_ACT_NONE;
    }
    return SCALE_ACT_NONE;
}

bool scale_brew_auto_start(scale_brew_t *b, uint32_t start_ms)
{
    if (b->state != SCALE_BREW_ARMED) return false;
    b->state = SCALE_BREW_RUNNING;
    b->running_since_ms = start_ms;
    return true;
}

bool scale_brew_auto_stop(scale_brew_t *b, uint32_t stop_ms)
{
    if (b->state != SCALE_BREW_RUNNING) return false;
    if ((int32_t)(stop_ms - b->running_since_ms) > 0) b->accumulated_ms += stop_ms - b->running_since_ms;
    b->state = SCALE_BREW_STOPPED;
    return true;
}

uint32_t scale_brew_elapsed_ms(const scale_brew_t *b, uint32_t now_ms)
{
    uint32_t e = b->accumulated_ms;
    if (b->state == SCALE_BREW_RUNNING) e += (uint32_t)(now_ms - b->running_since_ms);
    return e;
}

static void log_decimate(scale_brew_t *b)
{
    uint16_t j = 0;
    for (uint16_t i = 0; i < b->log_n; i += 2) b->log[j++] = b->log[i];
    b->log_n = j;
    b->log_interval_ms *= 2;
}

void scale_brew_push(scale_brew_t *b, uint32_t now_ms, int32_t net_cg, int32_t flow_cg_s)
{
    b->last_net_cg = net_cg;
    if (b->state != SCALE_BREW_RUNNING) return;
    if (flow_cg_s > b->peak_flow_cg_s) b->peak_flow_cg_s = flow_cg_s;
    if (b->log_any && (uint32_t)(now_ms - b->last_log_ms) < b->log_interval_ms) return;
    if (b->log_n >= SCALE_BREW_LOG_MAX) log_decimate(b);
    b->log[b->log_n].t_ms = scale_brew_elapsed_ms(b, now_ms);
    b->log[b->log_n].w_cg = net_cg;
    b->log_n++;
    b->last_log_ms = now_ms;
    b->log_any = true;
}

void scale_brew_summary(const scale_brew_t *b, uint32_t now_ms, scale_brew_summary_t *o)
{
    o->yield_cg = b->last_net_cg;
    o->duration_ms = scale_brew_elapsed_ms(b, now_ms);
    o->avg_flow_cg_s = o->duration_ms ? (int32_t)(((int64_t)o->yield_cg * 1000) / (int64_t)o->duration_ms) : 0;
    o->peak_flow_cg_s = b->peak_flow_cg_s;
    o->dose_cg = b->dose_cg;
    o->ratio_x100 = b->dose_cg > 0 ? (int32_t)(((int64_t)o->yield_cg * 100) / b->dose_cg) : 0;
}
