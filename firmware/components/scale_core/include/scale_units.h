#pragma once
/*
 * scale_units: raw HX711 counts <-> weight.
 *
 * Conventions (see docs/conventions.md):
 *   weight = int32 centigrams (1 cg = 0.01 g), time = int32/uint32 milliseconds.
 *   No floating point in scale_core: the C6 has no FPU.
 */
#include <stdint.h>
#include <stdbool.h>

#define SCALE_CG_PER_G   100
#define SCALE_CG_PER_KG  100000

typedef struct {
    int32_t offset;         /* raw counts at zero load */
    int32_t counts_per_kg;  /* raw counts per 1 kg; must be non-zero. Sign carries wiring polarity. */
} scale_cal_t;

/* Convert a raw 24-bit sign-extended HX711 reading to centigrams (rounded half away from zero). */
int32_t scale_raw_to_cg(const scale_cal_t *cal, int32_t raw);

/* Derive a calibration from two readings: zero_raw at no load, known_raw with known_mass_g on the platform.
 * Returns false (cal untouched) if known_mass_g <= 0 or both readings are equal. */
bool scale_cal_from_known_mass(scale_cal_t *cal, int32_t zero_raw, int32_t known_raw, int32_t known_mass_g);

/* Sign-extend a raw 24-bit HX711 word (bits 23..0) to int32. */
int32_t scale_sign_extend_24(uint32_t raw24);
