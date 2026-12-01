#include "scale_units.h"

int32_t scale_sign_extend_24(uint32_t raw24)
{
    raw24 &= 0x00FFFFFFu;
    return (raw24 & 0x00800000u) ? (int32_t)(raw24 | 0xFF000000u) : (int32_t)raw24;
}

int32_t scale_raw_to_cg(const scale_cal_t *cal, int32_t raw)
{
    int64_t num = ((int64_t)raw - (int64_t)cal->offset) * SCALE_CG_PER_KG;
    int64_t den = cal->counts_per_kg;
    /* round half away from zero, correct for sign of numerator and denominator */
    bool neg = (num < 0) != (den < 0);
    int64_t anum = num < 0 ? -num : num;
    int64_t aden = den < 0 ? -den : den;
    int64_t q = (anum + aden / 2) / aden;
    return (int32_t)(neg ? -q : q);
}

bool scale_cal_from_known_mass(scale_cal_t *cal, int32_t zero_raw, int32_t known_raw, int32_t known_mass_g)
{
    int64_t delta = (int64_t)known_raw - (int64_t)zero_raw;
    if (known_mass_g <= 0 || delta == 0) {
        return false;
    }
    /* counts_per_kg = delta * 1000 / mass_g, rounded half away from zero */
    int64_t num = delta * 1000;
    int64_t adelta = num < 0 ? -num : num;
    int64_t q = (adelta + known_mass_g / 2) / known_mass_g;
    cal->offset = zero_raw;
    cal->counts_per_kg = (int32_t)(num < 0 ? -q : q);
    return true;
}
