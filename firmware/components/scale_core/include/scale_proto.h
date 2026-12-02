#pragma once
/* Wire formats for BLE (docs/protocol.md is the spec; keep both in step).
 * Pure byte packing, no BLE stack: everything here is unit-tested on the host.
 * All multi-byte fields of the custom service are little-endian. The Decent frames follow Decent's own
 * (big-endian) layout. */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "scale_brew.h"

#define SCALE_PROTO_VERSION 1
#define SCALE_LIVE_LEN      16
#define SCALE_STATE_LEN     11
#define SCALE_SUMMARY_LEN   20
#define SCALE_DECENT_LEN    7

/* ---- live frame (notify, ~10 Hz while active) ---- */
#define SCALE_LIVE_F_STABLE   (1u << 0)
#define SCALE_LIVE_F_UNCAL    (1u << 1)

typedef struct {
    uint8_t  seq;               /* wraps; lets a client spot dropped notifications */
    uint8_t  flags;
    uint8_t  mode;              /* scale_mode_t */
    uint8_t  state;             /* scale_brew_state_t */
    int32_t  weight_cg;         /* net weight, 0.01 g */
    int16_t  flow_cg_s;         /* 0.01 g/s, saturated */
    uint32_t elapsed_ms;        /* brew timer */
    uint8_t  battery_pct;
} scale_live_t;

void scale_live_encode(const scale_live_t *l, uint8_t out[SCALE_LIVE_LEN]);
bool scale_live_decode(const uint8_t *in, size_t n, scale_live_t *l);

/* ---- state frame (read + notify on change) ---- */
#define SCALE_STATE_F_AUTO_START (1u << 0)
#define SCALE_STATE_F_UNITS_OZ   (1u << 1)
#define SCALE_STATE_F_UNCAL      (1u << 2)
#define SCALE_STATE_F_BATT_LOW   (1u << 3)

typedef struct {
    uint8_t  version;           /* SCALE_PROTO_VERSION */
    uint8_t  mode, state, battery_pct, flags;
    uint16_t battery_mv;
    int32_t  dose_cg;
} scale_state_t;

void scale_state_encode(const scale_state_t *s, uint8_t out[SCALE_STATE_LEN]);
bool scale_state_decode(const uint8_t *in, size_t n, scale_state_t *s);

/* ---- brew summary (read + notify when a brew stops) ---- */
typedef struct {
    int32_t  yield_cg, dose_cg;
    uint32_t duration_ms;
    int16_t  avg_flow_cg_s, peak_flow_cg_s, ratio_x100;
    uint16_t n_points;          /* points in the on-device log (curve download is reserved for v1.1) */
} scale_summary_wire_t;

void scale_summary_to_wire(const scale_brew_summary_t *s, uint16_t n_points, scale_summary_wire_t *w);
void scale_summary_encode(const scale_summary_wire_t *w, uint8_t out[SCALE_SUMMARY_LEN]);
bool scale_summary_decode(const uint8_t *in, size_t n, scale_summary_wire_t *w);

/* ---- commands (write to the command characteristic) ---- */
typedef enum {
    SCALE_CMD_NONE = 0,
    SCALE_CMD_TARE = 1,
    SCALE_CMD_TIMER_START = 2,      /* starts or resumes; from weigh mode it switches to pour-over first */
    SCALE_CMD_TIMER_STOP = 3,
    SCALE_CMD_TIMER_RESET = 4,
    SCALE_CMD_SET_MODE = 5,         /* arg: scale_mode_t */
    SCALE_CMD_SET_AUTO_START = 6    /* arg: 0 / 1 */
} scale_cmd_op_t;

typedef struct { scale_cmd_op_t op; uint8_t arg; } scale_cmd_t;

typedef enum { SCALE_PROTO_OK = 0, SCALE_PROTO_ERR_LEN = 1, SCALE_PROTO_ERR_OP = 2, SCALE_PROTO_ERR_ARG = 3 } scale_proto_err_t;

scale_proto_err_t scale_cmd_parse(const uint8_t *in, size_t n, scale_cmd_t *c);
size_t scale_cmd_encode(const scale_cmd_t *c, uint8_t out[2]);   /* for tests and the host client */

/* ---- Decent Scale compatibility (FFF0 service) ---- */
typedef enum {
    SCALE_DECENT_INVALID = 0, SCALE_DECENT_TARE, SCALE_DECENT_TIMER_START, SCALE_DECENT_TIMER_STOP,
    SCALE_DECENT_TIMER_ZERO, SCALE_DECENT_LED, SCALE_DECENT_HEARTBEAT, SCALE_DECENT_POWER_OFF
} scale_decent_cmd_t;

uint8_t scale_decent_xor(const uint8_t *p, size_t n);                  /* xor of n bytes */
void scale_decent_weight(uint8_t out[SCALE_DECENT_LEN], int32_t weight_cg, bool stable);
void scale_decent_tare_ack(uint8_t out[SCALE_DECENT_LEN], uint8_t counter);
/* The checksum is not enforced (BLE has its own CRC and the Half Decent Scale ignores it too). */
scale_decent_cmd_t scale_decent_parse(const uint8_t *in, size_t n);
/* Map to the common command; returns false for commands with no scale-side action (LED, heartbeat, power off). */
bool scale_decent_to_cmd(scale_decent_cmd_t d, scale_cmd_t *c);

/* ---- notification pacing ---- */
typedef struct { uint32_t last_ms; int32_t last_cg; bool sent_any; } scale_pace_t;

#define SCALE_PACE_ACTIVE_MS 100
#define SCALE_PACE_IDLE_MS   1000
#define SCALE_PACE_DELTA_CG  5

/* True when a frame should go out now. Active (timer running, weight not stable, or a weight change of
 * >= 0.05 g since the last frame) means every 100 ms; otherwise once a second. fixed_ms > 0 forces that interval. */
bool scale_pace_due(scale_pace_t *p, uint32_t now_ms, int32_t weight_cg, bool active, uint32_t fixed_ms);
