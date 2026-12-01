#pragma once
/* Flow rate by least-squares slope over a sliding window of decimated points. */
#include <stdint.h>
#include <stdbool.h>

#define SCALE_FLOW_MAX 32
typedef struct {
    uint32_t t[SCALE_FLOW_MAX];
    int32_t  w[SCALE_FLOW_MAX];
    uint8_t  n, count, idx;
    uint32_t min_dt_ms, last_ms;
    bool     any;
} scale_flow_t;

/* Window length is about n_points * min_dt_ms (e.g. 8 x 100 ms = 0.8 s). */
void    scale_flow_init(scale_flow_t *f, uint8_t n_points, uint32_t min_dt_ms);
void    scale_flow_push(scale_flow_t *f, uint32_t now_ms, int32_t w_cg);
/* Slope in centigrams per second (100 = 1 g/s). 0 until 3 points exist. */
int32_t scale_flow_cg_per_s(const scale_flow_t *f);
void    scale_flow_reset(scale_flow_t *f);
