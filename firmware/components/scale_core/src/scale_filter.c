#include "scale_filter.h"

static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : (v > hi ? hi : v); }
static int64_t abs64(int64_t v) { return v < 0 ? -v : v; }

/* ---- median ---- */
void scale_median_init(scale_median_t *m, uint8_t n)
{
    if (n < 1) n = 1;
    if (n > SCALE_MEDIAN_MAX) n = SCALE_MEDIAN_MAX;
    if ((n & 1u) == 0) n--;
    m->n = n;
    m->count = 0;
    m->idx = 0;
}

int32_t scale_median_push(scale_median_t *m, int32_t x)
{
    m->buf[m->idx] = x;
    m->idx = (uint8_t)((m->idx + 1) % m->n);
    if (m->count < m->n) m->count++;

    int32_t s[SCALE_MEDIAN_MAX];
    for (uint8_t i = 0; i < m->count; i++) {
        int32_t v = m->buf[i];
        uint8_t j = i;
        while (j > 0 && s[j - 1] > v) { s[j] = s[j - 1]; j--; }
        s[j] = v;
    }
    return s[m->count / 2];
}

/* ---- smoothing ---- */
void scale_smooth_init(scale_smooth_t *s, const scale_smooth_cfg_t *cfg)
{
    s->cfg = *cfg;
    s->cfg.slow_k = clamp_i32(s->cfg.slow_k, 1, 256);
    s->cfg.fast_k = clamp_i32(s->cfg.fast_k, s->cfg.slow_k, 256);
    if (s->cfg.dead_cg < 0) s->cfg.dead_cg = 0;
    if (s->cfg.step_cg <= s->cfg.dead_cg) s->cfg.step_cg = s->cfg.dead_cg + 1;
    s->y256 = 0;
    s->init = false;
}

void scale_smooth_reset(scale_smooth_t *s) { s->init = false; }

int32_t scale_smooth_push(scale_smooth_t *s, int32_t x)
{
    if (!s->init) {
        s->y256 = (int64_t)x * 256;
        s->init = true;
    } else {
        int64_t d = (int64_t)x * 256 - s->y256;
        int64_t err_cg = abs64(d) / 256;
        int64_t span = s->cfg.step_cg - s->cfg.dead_cg;
        int64_t t = err_cg - s->cfg.dead_cg;
        if (t < 0) t = 0;
        if (t > span) t = span;
        int64_t k = s->cfg.slow_k + ((int64_t)(s->cfg.fast_k - s->cfg.slow_k) * t) / span;
        s->y256 += (d * k) / 256;
    }
    int64_t y = s->y256;
    return (int32_t)((y >= 0 ? (y + 128) : (y - 128)) / 256);
}

/* ---- display ---- */
static int32_t round_to_step(int32_t v, int32_t step)
{
    int32_t half = step / 2;
    return ((v >= 0 ? v + half : v - half) / step) * step;
}

void scale_display_init(scale_display_t *d, int32_t step_cg, int32_t hyst_cg)
{
    d->step_cg = step_cg < 1 ? 1 : step_cg;
    d->hyst_cg = hyst_cg < 0 ? 0 : hyst_cg;
    d->shown_cg = 0;
    d->init = false;
}

int32_t scale_display_push(scale_display_t *d, int32_t y_cg)
{
    if (!d->init) {
        d->shown_cg = round_to_step(y_cg, d->step_cg);
        d->init = true;
    } else {
        int32_t diff = y_cg - d->shown_cg;
        if (diff < 0) diff = -diff;
        if (diff >= d->step_cg / 2 + d->hyst_cg) {
            d->shown_cg = round_to_step(y_cg, d->step_cg);
        }
    }
    return d->shown_cg;
}
