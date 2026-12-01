#include "scale_flow.h"

void scale_flow_init(scale_flow_t *f, uint8_t n_points, uint32_t min_dt_ms)
{
    if (n_points < 3) n_points = 3;
    if (n_points > SCALE_FLOW_MAX) n_points = SCALE_FLOW_MAX;
    f->n = n_points;
    f->min_dt_ms = min_dt_ms;
    scale_flow_reset(f);
}

void scale_flow_reset(scale_flow_t *f)
{
    f->count = 0;
    f->idx = 0;
    f->any = false;
    f->last_ms = 0;
}

void scale_flow_push(scale_flow_t *f, uint32_t now_ms, int32_t w_cg)
{
    if (f->any && (uint32_t)(now_ms - f->last_ms) < f->min_dt_ms) return;
    f->any = true;
    f->last_ms = now_ms;
    f->t[f->idx] = now_ms;
    f->w[f->idx] = w_cg;
    f->idx = (uint8_t)((f->idx + 1) % f->n);
    if (f->count < f->n) f->count++;
}

int32_t scale_flow_cg_per_s(const scale_flow_t *f)
{
    if (f->count < 3) return 0;
    uint8_t first = (uint8_t)((f->idx + f->n - f->count) % f->n);   /* oldest */
    uint32_t t0 = f->t[first];
    int64_t st = 0, sw = 0, stt = 0, stw = 0;
    int64_t n = f->count;
    for (uint8_t i = 0; i < f->count; i++) {
        uint8_t k = (uint8_t)((first + i) % f->n);
        int64_t ti = (int64_t)(uint32_t)(f->t[k] - t0);
        int64_t wi = f->w[k];
        st += ti; sw += wi; stt += ti * ti; stw += ti * wi;
    }
    int64_t den = n * stt - st * st;
    if (den == 0) return 0;
    int64_t num = (n * stw - st * sw) * 1000;     /* per second */
    int64_t aden = den < 0 ? -den : den;
    int64_t anum = num < 0 ? -num : num;
    int64_t q = (anum + aden / 2) / aden;
    return (int32_t)(((num < 0) != (den < 0)) ? -q : q);
}
