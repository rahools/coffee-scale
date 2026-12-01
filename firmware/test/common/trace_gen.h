#pragma once
/* Synthetic load-cell signal generator for host tests. Deterministic (fixed seeds).
 * Noise model from the M0 budget: ~0.14 g rms per raw sample at 80 SPS = 14 cg. */
#include <stdint.h>
#include <math.h>

typedef struct { uint32_t s; } rng_t;
static inline void rng_seed(rng_t *r, uint32_t seed) { r->s = seed ? seed : 1u; }
static inline uint32_t rng_u32(rng_t *r) { r->s ^= r->s << 13; r->s ^= r->s >> 17; r->s ^= r->s << 5; return r->s; }
static inline double rng_gauss(rng_t *r)   /* Irwin-Hall approximation, sigma = 1 */
{
    double a = 0;
    for (int i = 0; i < 12; i++) a += (double)(rng_u32(r) >> 8) / 16777216.0;
    return a - 6.0;
}

#define SAMPLE_MS 12   /* ~83 Hz; close enough to 80 SPS */
#define NOISE_CG 14.0

static inline int32_t noisy(rng_t *r, double true_cg) { return (int32_t)lround(true_cg + NOISE_CG * rng_gauss(r)); }
