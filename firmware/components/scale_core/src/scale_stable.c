#include "scale_stable.h"

void scale_stable_init(scale_stable_t *s, uint8_t n, int32_t band_cg)
{
    if (n < 2) n = 2;
    if (n > SCALE_STABLE_MAX) n = SCALE_STABLE_MAX;
    s->n = n;
    s->band_cg = band_cg;
    s->count = 0;
    s->idx = 0;
}

void scale_stable_reset(scale_stable_t *s) { s->count = 0; s->idx = 0; }

bool scale_stable_push(scale_stable_t *s, int32_t x)
{
    s->buf[s->idx] = x;
    s->idx = (uint8_t)((s->idx + 1) % s->n);
    if (s->count < s->n) s->count++;
    if (s->count < s->n) return false;
    int32_t lo = s->buf[0], hi = s->buf[0];
    for (uint8_t i = 1; i < s->n; i++) {
        if (s->buf[i] < lo) lo = s->buf[i];
        if (s->buf[i] > hi) hi = s->buf[i];
    }
    return (hi - lo) <= s->band_cg;
}

void scale_tare_init(scale_tare_t *t, int32_t zt_band_cg, uint32_t zt_interval_ms)
{
    t->tare_cg = 0;
    t->zt_band_cg = zt_band_cg;
    t->zt_interval_ms = zt_interval_ms;
    t->zt_since_ms = 0;
}

int32_t scale_tare_net(const scale_tare_t *t, int32_t gross_cg) { return gross_cg - t->tare_cg; }

void scale_tare_set(scale_tare_t *t, int32_t gross_cg) { t->tare_cg = gross_cg; }

void scale_zero_track(scale_tare_t *t, int32_t gross_cg, bool stable, uint32_t now_ms)
{
    int32_t net = gross_cg - t->tare_cg;
    int32_t anet = net < 0 ? -net : net;
    if (!stable || anet > t->zt_band_cg || net == 0) {
        t->zt_since_ms = now_ms;       /* hold timer restarts */
        return;
    }
    if ((uint32_t)(now_ms - t->zt_since_ms) >= t->zt_interval_ms) {
        t->tare_cg += (net > 0) ? 1 : -1;
        t->zt_since_ms = now_ms;
    }
}
