#include "scale_chain.h"

void scale_chain_default_cfg(scale_chain_cfg_t *c)
{
    c->median_n = 5;
    c->smooth.slow_k = 32;       /* 1/8 per sample at 80 Hz */
    c->smooth.fast_k = 192;
    c->smooth.dead_cg = 45;      /* ~3x raw noise rms (14 cg): noise never speeds the filter up */
    c->smooth.step_cg = 150;     /* 1.5 g error -> fastest */
    c->display_step_cg = 10;     /* 0.1 g */
    c->display_hyst_cg = 5;
    c->zero_snap_cg = 6;         /* 0.06 g */
    c->rest_k = 8;               /* ~1/32 per sample while stable */
    c->stable_n = 16;            /* 0.2 s at 80 Hz */
    c->stable_band_cg = 15;      /* 0.15 g: about 4x smoothed noise rms (3.7 cg) */
    c->zt_band_cg = 30;          /* track within 0.3 g */
    c->zt_interval_ms = 1000;
    c->flow_points = 8;
    c->flow_dt_ms = 100;
    scale_auto_default_cfg(&c->auto_cfg);
}

void scale_chain_init(scale_chain_t *c, const scale_chain_cfg_t *cfg)
{
    c->cfg = *cfg;
    scale_median_init(&c->median, cfg->median_n);
    scale_smooth_init(&c->smooth, &cfg->smooth);
    scale_display_init(&c->display, cfg->display_step_cg, cfg->display_hyst_cg);
    scale_stable_init(&c->stable, cfg->stable_n, cfg->stable_band_cg);
    scale_tare_init(&c->tare, cfg->zt_band_cg, cfg->zt_interval_ms);
    scale_flow_init(&c->flow, cfg->flow_points, cfg->flow_dt_ms);
    scale_auto_init(&c->autod, &cfg->auto_cfg);
    c->auto_enabled = false;
    c->rest_init = false;
}

scale_chain_out_t scale_chain_push(scale_chain_t *c, uint32_t now_ms, int32_t gross_cg)
{
    scale_chain_out_t o;
    int32_t m = scale_median_push(&c->median, gross_cg);
    o.gross_cg = scale_smooth_push(&c->smooth, m);
    o.net_cg = scale_tare_net(&c->tare, o.gross_cg);
    o.stable = scale_stable_push(&c->stable, o.net_cg);
    scale_zero_track(&c->tare, o.gross_cg, o.stable, now_ms);
    scale_flow_push(&c->flow, now_ms, o.net_cg);
    o.flow_cg_s = scale_flow_cg_per_s(&c->flow);
    /* While stable, average harder; while moving, follow the signal. Keeps a resting value from flickering. */
    int64_t net256 = (int64_t)o.net_cg * 256;
    if (!c->rest_init || !o.stable) {
        c->rest256 = net256;
        c->rest_init = true;
    } else {
        c->rest256 += ((net256 - c->rest256) * c->cfg.rest_k) / 256;
    }
    int64_t r = c->rest256;
    int32_t rest_cg = (int32_t)((r >= 0 ? (r + 128) : (r - 128)) / 256);
    o.shown_cg = scale_display_push(&c->display, rest_cg);
    if (o.stable && rest_cg >= -c->cfg.zero_snap_cg && rest_cg <= c->cfg.zero_snap_cg) {
        o.shown_cg = 0;
        c->display.shown_cg = 0;
    }
    o.event = SCALE_AUTO_EVENT_NONE;
    if (c->auto_enabled) {
        o.event = scale_auto_push(&c->autod, now_ms, o.net_cg, o.flow_cg_s, o.stable);
    }
    return o;
}

void scale_chain_tare(scale_chain_t *c)
{
    scale_tare_set(&c->tare, (int32_t)(c->smooth.y256 / 256));
    scale_stable_reset(&c->stable);
    scale_flow_reset(&c->flow);
    c->rest_init = false;
    scale_display_init(&c->display, c->cfg.display_step_cg, c->cfg.display_hyst_cg);
}

void scale_chain_auto_arm(scale_chain_t *c, bool on)
{
    c->auto_enabled = on;
    if (on) scale_auto_arm(&c->autod);
}
