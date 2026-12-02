#pragma once
/* Brew session (decision D1: the scale owns it): mode, timer with resume, weight log and summary.
 *
 * Button A short:  weigh mode -> tare
 *                  IDLE -> tare, ARMED   |  ARMED -> start  |  RUNNING -> stop  |  STOPPED -> resume
 * Button A long:   reset to IDLE (timer, log and dose cleared)
 * Auto-start moves ARMED -> RUNNING (back-dated); auto-stop moves RUNNING -> STOPPED (back-dated).
 * Espresso: pressing A in IDLE records the weight on the scale as the dose (if >= 5 g), then tares. */
#include <stdint.h>
#include <stdbool.h>

#define SCALE_BREW_LOG_MAX 1200

typedef enum { SCALE_MODE_WEIGH = 0, SCALE_MODE_POUR_OVER, SCALE_MODE_ESPRESSO, SCALE_MODE_COUNT } scale_mode_t;
typedef enum { SCALE_BREW_IDLE = 0, SCALE_BREW_ARMED, SCALE_BREW_RUNNING, SCALE_BREW_STOPPED } scale_brew_state_t;
typedef enum { SCALE_ACT_NONE = 0, SCALE_ACT_TARE } scale_act_t;

typedef struct { uint32_t t_ms; int32_t w_cg; } scale_brew_pt_t;

typedef struct {
    int32_t  yield_cg;
    uint32_t duration_ms;
    int32_t  avg_flow_cg_s;
    int32_t  peak_flow_cg_s;
    int32_t  dose_cg;
    int32_t  ratio_x100;      /* yield/dose * 100 (200 = 1:2.0); 0 if no dose */
} scale_brew_summary_t;

typedef struct {
    scale_mode_t mode;
    scale_brew_state_t state;
    uint32_t running_since_ms, accumulated_ms;
    int32_t  dose_cg, last_net_cg, peak_flow_cg_s;
    scale_brew_pt_t log[SCALE_BREW_LOG_MAX];
    uint16_t log_n;
    uint32_t log_interval_ms, last_log_ms;
    bool     log_any;
} scale_brew_t;

void scale_brew_init(scale_brew_t *b);
void scale_brew_set_mode(scale_brew_t *b, scale_mode_t mode);   /* resets the session */
scale_mode_t scale_brew_next_mode(scale_brew_t *b);             /* B short: cycle and reset */
scale_act_t scale_brew_press_a(scale_brew_t *b, uint32_t now_ms, int32_t net_cg);
void scale_brew_reset(scale_brew_t *b);                         /* A long */
bool scale_brew_auto_start(scale_brew_t *b, uint32_t start_ms); /* only from ARMED */
bool scale_brew_auto_stop(scale_brew_t *b, uint32_t stop_ms);   /* only from RUNNING */
void scale_brew_push(scale_brew_t *b, uint32_t now_ms, int32_t net_cg, int32_t flow_cg_s);
uint32_t scale_brew_elapsed_ms(const scale_brew_t *b, uint32_t now_ms);
void scale_brew_summary(const scale_brew_t *b, uint32_t now_ms, scale_brew_summary_t *out);
