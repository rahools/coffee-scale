#include "scale_proto.h"

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

static int16_t sat16(int32_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v; }

/* ---------------- live ---------------- */
void scale_live_encode(const scale_live_t *l, uint8_t out[SCALE_LIVE_LEN])
{
    out[0] = l->seq; out[1] = l->flags; out[2] = l->mode; out[3] = l->state;
    put32(out + 4, (uint32_t)l->weight_cg);
    put16(out + 8, (uint16_t)l->flow_cg_s);
    put32(out + 10, l->elapsed_ms);
    out[14] = l->battery_pct;
    out[15] = 0;
}

bool scale_live_decode(const uint8_t *in, size_t n, scale_live_t *l)
{
    if (n < SCALE_LIVE_LEN) return false;
    l->seq = in[0]; l->flags = in[1]; l->mode = in[2]; l->state = in[3];
    l->weight_cg = (int32_t)get32(in + 4);
    l->flow_cg_s = (int16_t)get16(in + 8);
    l->elapsed_ms = get32(in + 10);
    l->battery_pct = in[14];
    return true;
}

/* ---------------- state ---------------- */
void scale_state_encode(const scale_state_t *s, uint8_t out[SCALE_STATE_LEN])
{
    out[0] = s->version; out[1] = s->mode; out[2] = s->state; out[3] = s->battery_pct; out[4] = s->flags;
    put16(out + 5, s->battery_mv);
    put32(out + 7, (uint32_t)s->dose_cg);
}

bool scale_state_decode(const uint8_t *in, size_t n, scale_state_t *s)
{
    if (n < SCALE_STATE_LEN) return false;
    s->version = in[0]; s->mode = in[1]; s->state = in[2]; s->battery_pct = in[3]; s->flags = in[4];
    s->battery_mv = get16(in + 5);
    s->dose_cg = (int32_t)get32(in + 7);
    return true;
}

/* ---------------- summary ---------------- */
void scale_summary_to_wire(const scale_brew_summary_t *s, uint16_t n_points, scale_summary_wire_t *w)
{
    w->yield_cg = s->yield_cg;
    w->dose_cg = s->dose_cg;
    w->duration_ms = s->duration_ms;
    w->avg_flow_cg_s = sat16(s->avg_flow_cg_s);
    w->peak_flow_cg_s = sat16(s->peak_flow_cg_s);
    w->ratio_x100 = sat16(s->ratio_x100);
    w->n_points = n_points;
}

void scale_summary_encode(const scale_summary_wire_t *w, uint8_t out[SCALE_SUMMARY_LEN])
{
    put32(out + 0, (uint32_t)w->yield_cg);
    put32(out + 4, w->duration_ms);
    put32(out + 8, (uint32_t)w->dose_cg);
    put16(out + 12, (uint16_t)w->avg_flow_cg_s);
    put16(out + 14, (uint16_t)w->peak_flow_cg_s);
    put16(out + 16, (uint16_t)w->ratio_x100);
    put16(out + 18, w->n_points);
}

bool scale_summary_decode(const uint8_t *in, size_t n, scale_summary_wire_t *w)
{
    if (n < SCALE_SUMMARY_LEN) return false;
    w->yield_cg = (int32_t)get32(in + 0);
    w->duration_ms = get32(in + 4);
    w->dose_cg = (int32_t)get32(in + 8);
    w->avg_flow_cg_s = (int16_t)get16(in + 12);
    w->peak_flow_cg_s = (int16_t)get16(in + 14);
    w->ratio_x100 = (int16_t)get16(in + 16);
    w->n_points = get16(in + 18);
    return true;
}

/* ---------------- commands ---------------- */
scale_proto_err_t scale_cmd_parse(const uint8_t *in, size_t n, scale_cmd_t *c)
{
    if (n < 1) return SCALE_PROTO_ERR_LEN;
    c->op = SCALE_CMD_NONE; c->arg = 0;
    switch (in[0]) {
    case SCALE_CMD_TARE: case SCALE_CMD_TIMER_START: case SCALE_CMD_TIMER_STOP: case SCALE_CMD_TIMER_RESET:
        if (n != 1) return SCALE_PROTO_ERR_LEN;
        c->op = (scale_cmd_op_t)in[0];
        return SCALE_PROTO_OK;
    case SCALE_CMD_SET_MODE:
        if (n != 2) return SCALE_PROTO_ERR_LEN;
        if (in[1] >= SCALE_MODE_COUNT) return SCALE_PROTO_ERR_ARG;
        c->op = SCALE_CMD_SET_MODE; c->arg = in[1];
        return SCALE_PROTO_OK;
    case SCALE_CMD_SET_AUTO_START:
        if (n != 2) return SCALE_PROTO_ERR_LEN;
        if (in[1] > 1) return SCALE_PROTO_ERR_ARG;
        c->op = SCALE_CMD_SET_AUTO_START; c->arg = in[1];
        return SCALE_PROTO_OK;
    default:
        return SCALE_PROTO_ERR_OP;
    }
}

size_t scale_cmd_encode(const scale_cmd_t *c, uint8_t out[2])
{
    out[0] = (uint8_t)c->op;
    if (c->op == SCALE_CMD_SET_MODE || c->op == SCALE_CMD_SET_AUTO_START) { out[1] = c->arg; return 2; }
    return 1;
}

/* ---------------- Decent ---------------- */
uint8_t scale_decent_xor(const uint8_t *p, size_t n)
{
    uint8_t x = 0;
    for (size_t i = 0; i < n; i++) x ^= p[i];
    return x;
}

static int32_t cg_to_dg(int32_t cg)       /* 0.01 g -> 0.1 g, half away from zero */
{
    return cg >= 0 ? (cg + 5) / 10 : -((-cg + 5) / 10);
}

void scale_decent_weight(uint8_t out[SCALE_DECENT_LEN], int32_t weight_cg, bool stable)
{
    int16_t dg = sat16(cg_to_dg(weight_cg));
    out[0] = 0x03; out[1] = stable ? 0xCE : 0xCA;
    out[2] = (uint8_t)((uint16_t)dg >> 8); out[3] = (uint8_t)dg;
    out[4] = 0; out[5] = 0;
    out[6] = scale_decent_xor(out, 6);
}

void scale_decent_tare_ack(uint8_t out[SCALE_DECENT_LEN], uint8_t counter)
{
    out[0] = 0x03; out[1] = 0x0F; out[2] = counter; out[3] = 0; out[4] = 0; out[5] = 0xFE;
    out[6] = scale_decent_xor(out, 6);
}

scale_decent_cmd_t scale_decent_parse(const uint8_t *in, size_t n)
{
    if (n < SCALE_DECENT_LEN || in[0] != 0x03) return SCALE_DECENT_INVALID;
    switch (in[1]) {
    case 0x0F: return SCALE_DECENT_TARE;
    case 0x0B:
        if (in[2] == 0x03) return SCALE_DECENT_TIMER_START;
        if (in[2] == 0x00) return SCALE_DECENT_TIMER_STOP;
        if (in[2] == 0x02) return SCALE_DECENT_TIMER_ZERO;
        return SCALE_DECENT_INVALID;
    case 0x0A:
        if (in[2] == 0x03 && in[3] == 0xFF && in[4] == 0xFF) return SCALE_DECENT_HEARTBEAT;
        if (in[2] == 0x02) return SCALE_DECENT_POWER_OFF;
        if (in[2] <= 0x01) return SCALE_DECENT_LED;
        return SCALE_DECENT_INVALID;
    default: return SCALE_DECENT_INVALID;
    }
}

bool scale_decent_to_cmd(scale_decent_cmd_t d, scale_cmd_t *c)
{
    c->arg = 0;
    switch (d) {
    case SCALE_DECENT_TARE:        c->op = SCALE_CMD_TARE; return true;
    case SCALE_DECENT_TIMER_START: c->op = SCALE_CMD_TIMER_START; return true;
    case SCALE_DECENT_TIMER_STOP:  c->op = SCALE_CMD_TIMER_STOP; return true;
    case SCALE_DECENT_TIMER_ZERO:  c->op = SCALE_CMD_TIMER_RESET; return true;
    default: c->op = SCALE_CMD_NONE; return false;
    }
}

/* ---------------- pacing ---------------- */
bool scale_pace_due(scale_pace_t *p, uint32_t now_ms, int32_t weight_cg, bool active, uint32_t fixed_ms)
{
    uint32_t since = now_ms - p->last_ms;
    int32_t d = weight_cg - p->last_cg;
    if (d < 0) d = -d;
    uint32_t want;
    if (fixed_ms) want = fixed_ms;
    else want = (active || d >= SCALE_PACE_DELTA_CG) ? SCALE_PACE_ACTIVE_MS : SCALE_PACE_IDLE_MS;
    if (p->sent_any && since < want) return false;
    p->sent_any = true; p->last_ms = now_ms; p->last_cg = weight_cg;
    return true;
}
