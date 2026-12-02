#include "scale_calib.h"

const int32_t scale_calib_masses_g[4] = {100, 200, 500, 1000};

static void begin_capture(scale_calib_t *c)
{
    c->n = 0; c->sum = 0; c->lo = INT32_MAX; c->hi = INT32_MIN;
}

void scale_calib_start(scale_calib_t *c)
{
    c->state = SCALE_CAL_EMPTY;
    c->mass_idx = 2;
    c->restarts = 0;
    begin_capture(c);
}

void scale_calib_cancel(scale_calib_t *c) { c->state = SCALE_CAL_IDLE; }

int32_t scale_calib_mass_g(const scale_calib_t *c) { return scale_calib_masses_g[c->mass_idx % 4]; }

bool scale_calib_event(scale_calib_t *c, int btn, scale_btn_event_t ev)
{
    if (ev == SCALE_BTN_NONE) return false;
    if (c->state == SCALE_CAL_DONE || c->state == SCALE_CAL_FAILED) {
        c->state = SCALE_CAL_IDLE;     /* any press dismisses the result */
        return true;
    }
    if (btn == 1 && ev == SCALE_BTN_LONG) { scale_calib_cancel(c); return true; }
    switch (c->state) {
    case SCALE_CAL_EMPTY:
        if (btn == 1 && ev == SCALE_BTN_SHORT) { begin_capture(c); c->state = SCALE_CAL_CAPTURE_ZERO; }
        break;
    case SCALE_CAL_SELECT_MASS:
        if (btn == 0 && ev == SCALE_BTN_SHORT) c->mass_idx = (uint8_t)((c->mass_idx + 1) % 4);
        if (btn == 1 && ev == SCALE_BTN_SHORT) { begin_capture(c); c->state = SCALE_CAL_CAPTURE_MASS; }
        break;
    default:
        break;
    }
    return false;
}

void scale_calib_sample(scale_calib_t *c, int32_t raw)
{
    if (c->state != SCALE_CAL_CAPTURE_ZERO && c->state != SCALE_CAL_CAPTURE_MASS) return;
    c->n++;
    if (c->n <= SCALE_CAL_SETTLE_SAMPLES) return;
    c->sum += raw;
    if (raw < c->lo) c->lo = raw;
    if (raw > c->hi) c->hi = raw;
    if ((int64_t)c->hi - c->lo > SCALE_CAL_MAX_P2P_COUNTS) {   /* moved: start this capture over */
        c->restarts++;
        begin_capture(c);
        return;
    }
    if (c->n < SCALE_CAL_SETTLE_SAMPLES + SCALE_CAL_AVG_SAMPLES) return;

    int32_t avg = (int32_t)(c->sum / SCALE_CAL_AVG_SAMPLES);
    if (c->state == SCALE_CAL_CAPTURE_ZERO) {
        c->zero_raw = avg;
        c->state = SCALE_CAL_SELECT_MASS;
        return;
    }
    scale_cal_t cal;
    bool ok = scale_cal_from_known_mass(&cal, c->zero_raw, avg, scale_calib_mass_g(c));
    int32_t cpk = ok ? cal.counts_per_kg : 0;
    int32_t acpk = cpk < 0 ? -cpk : cpk;
    if (ok && acpk >= SCALE_CAL_MIN_CPK && acpk <= SCALE_CAL_MAX_CPK) {
        c->result = cal;
        c->state = SCALE_CAL_DONE;
    } else {
        c->state = SCALE_CAL_FAILED;
    }
}

int scale_calib_progress_pct(const scale_calib_t *c)
{
    if (c->state != SCALE_CAL_CAPTURE_ZERO && c->state != SCALE_CAL_CAPTURE_MASS) return 0;
    uint32_t total = SCALE_CAL_SETTLE_SAMPLES + SCALE_CAL_AVG_SAMPLES;
    return (int)((c->n > total ? total : c->n) * 100 / total);
}
