#include "scale_battery.h"

static const struct { int16_t mv; int8_t pct; } lut[] = {
    {4200, 100}, {4150, 95}, {4110, 90}, {4080, 85}, {4020, 80}, {3980, 75}, {3950, 70}, {3910, 65},
    {3870, 60}, {3850, 55}, {3840, 50}, {3820, 45}, {3800, 40}, {3790, 35}, {3770, 30}, {3750, 25},
    {3730, 20}, {3710, 15}, {3690, 10}, {3610, 5}, {3270, 0},
};
#define LUT_N ((int)(sizeof lut / sizeof lut[0]))

int32_t scale_batt_mv_from_pin(int32_t pin_mv, int32_t num, int32_t den)
{
    return den ? (pin_mv * num + den / 2) / den : 0;
}

int32_t scale_batt_percent(int32_t mv)
{
    if (mv >= lut[0].mv) return 100;
    if (mv <= lut[LUT_N - 1].mv) return 0;
    for (int i = 1; i < LUT_N; i++) {
        if (mv >= lut[i].mv) {
            int32_t span = lut[i - 1].mv - lut[i].mv;
            int32_t dp = lut[i - 1].pct - lut[i].pct;
            return lut[i].pct + ((mv - lut[i].mv) * dp + span / 2) / span;
        }
    }
    return 0;
}

void scale_batt_init(scale_batt_t *b, uint8_t n)
{
    if (n < 1) n = 1;
    if (n > SCALE_BATT_AVG_MAX) n = SCALE_BATT_AVG_MAX;
    b->n = n; b->count = 0; b->idx = 0;
    b->low = b->critical = false;
    b->avg_mv = 0;
}

int32_t scale_batt_push(scale_batt_t *b, int32_t mv)
{
    b->buf[b->idx] = mv;
    b->idx = (uint8_t)((b->idx + 1) % b->n);
    if (b->count < b->n) b->count++;
    int64_t sum = 0;
    for (uint8_t i = 0; i < b->count; i++) sum += b->buf[i];
    b->avg_mv = (int32_t)((sum + b->count / 2) / b->count);

    int32_t pct = scale_batt_percent(b->avg_mv);
    if (pct <= 15) b->low = true; else if (pct > 20) b->low = false;
    if (b->avg_mv <= 3300) b->critical = true; else if (b->avg_mv > 3400) b->critical = false;
    return b->avg_mv;
}
