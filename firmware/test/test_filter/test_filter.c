#include <unity.h>
#include <stdlib.h>
#include <stdio.h>
#include "scale_filter.h"
#include "scale_stable.h"
#include "scale_flow.h"
#include "trace_gen.h"

void setUp(void) {}
void tearDown(void) {}

static double rms(const int32_t *v, int n)
{
    double m = 0, s = 0;
    for (int i = 0; i < n; i++) m += v[i];
    m /= n;
    for (int i = 0; i < n; i++) s += (v[i] - m) * (v[i] - m);
    return sqrt(s / n);
}

void test_median_rejects_spike(void)
{
    scale_median_t m; scale_median_init(&m, 5);
    int32_t in[] = {100, 100, 100, 9999, 100, 100, 100};
    int32_t last = 0;
    for (unsigned i = 0; i < sizeof in / sizeof in[0]; i++) last = scale_median_push(&m, in[i]);
    TEST_ASSERT_EQUAL_INT32(100, last);
}

void test_median_even_n_and_fill(void)
{
    scale_median_t m; scale_median_init(&m, 4);
    TEST_ASSERT_EQUAL_UINT8(3, m.n);
    TEST_ASSERT_EQUAL_INT32(7, scale_median_push(&m, 7));
}

void test_smooth_constant_input_is_exact(void)
{
    scale_smooth_cfg_t c = {32, 192, 45, 150}; scale_smooth_t s; scale_smooth_init(&s, &c);
    int32_t y = 0;
    for (int i = 0; i < 200; i++) y = scale_smooth_push(&s, 12345);
    TEST_ASSERT_EQUAL_INT32(12345, y);
}

void test_smooth_reduces_noise(void)
{
    scale_smooth_cfg_t c = {32, 192, 45, 150}; scale_smooth_t s; scale_smooth_init(&s, &c);
    rng_t r; rng_seed(&r, 7);
    static int32_t raw[4000], out[4000];
    for (int i = 0; i < 4000; i++) { raw[i] = noisy(&r, 50000); out[i] = scale_smooth_push(&s, raw[i]); }
    double in_rms = rms(raw + 500, 3500), out_rms = rms(out + 500, 3500);
    TEST_ASSERT_TRUE_MESSAGE(fabs(in_rms - NOISE_CG) < 2.0, "generator sanity");
    char msg[80]; snprintf(msg, sizeof msg, "smoothed noise %.2f cg rms, need < 5", out_rms);
    TEST_ASSERT_TRUE_MESSAGE(out_rms < 5.0, msg);
    TEST_MESSAGE(msg);
}

void test_smooth_follows_step_quickly(void)
{
    scale_smooth_cfg_t c = {32, 192, 45, 150}; scale_smooth_t s; scale_smooth_init(&s, &c);
    for (int i = 0; i < 50; i++) scale_smooth_push(&s, 0);
    int steps = 0; int32_t y = 0;
    while (steps < 200) { y = scale_smooth_push(&s, 2000); steps++; if (abs(y - 2000) <= 10) break; }
    TEST_ASSERT_TRUE_MESSAGE(steps * SAMPLE_MS <= 500, "settle to 0.1 g within 0.5 s (Target)");
}

void test_display_no_flicker_at_boundary(void)
{
    scale_display_t d; scale_display_init(&d, 10, 3);
    int changes = 0; int32_t prev = scale_display_push(&d, 1000);
    /* sits on the 100.0/100.1 rounding boundary (1005) with jitter of +-2 cg */
    for (int i = 0; i < 1000; i++) {
        int32_t v = scale_display_push(&d, 1005 + ((i & 1) ? 2 : -2));
        if (v != prev) { changes++; prev = v; }
    }
    TEST_ASSERT_TRUE(changes <= 1);
}

void test_display_moves_on_real_change(void)
{
    scale_display_t d; scale_display_init(&d, 10, 3);
    scale_display_push(&d, 1000);
    TEST_ASSERT_EQUAL_INT32(1020, scale_display_push(&d, 1021));
    TEST_ASSERT_EQUAL_INT32(-20, scale_display_push(&d, -19 - 1));
}

void test_stable_detects_rest_and_motion(void)
{
    scale_stable_t s; scale_stable_init(&s, 8, 10);
    bool st = false;
    for (int i = 0; i < 8; i++) st = scale_stable_push(&s, 500 + (i & 1));
    TEST_ASSERT_TRUE(st);
    st = scale_stable_push(&s, 560);
    TEST_ASSERT_FALSE(st);
}

void test_tare_and_zero_tracking(void)
{
    scale_tare_t t; scale_tare_init(&t, 30, 1000);
    scale_tare_set(&t, 7000);
    TEST_ASSERT_EQUAL_INT32(0, scale_tare_net(&t, 7000));
    /* slow drift of +5 cg while stable: tare follows at 1 cg/s, never faster */
    uint32_t now = 0;
    for (int i = 0; i < 3000; i++) { now += 10; scale_zero_track(&t, 7005, true, now); }   /* 30 s */
    TEST_ASSERT_EQUAL_INT32(7005, t.tare_cg);
    /* a real load (outside the band) is never tracked out */
    int32_t before = t.tare_cg;
    for (int i = 0; i < 3000; i++) { now += 10; scale_zero_track(&t, 7005 + 500, true, now); }
    TEST_ASSERT_EQUAL_INT32(before, t.tare_cg);
    /* motion resets the hold */
    for (int i = 0; i < 3000; i++) { now += 10; scale_zero_track(&t, 7006, false, now); }
    TEST_ASSERT_EQUAL_INT32(before, t.tare_cg);
}

void test_flow_slope(void)
{
    scale_flow_t f; scale_flow_init(&f, 8, 100);
    /* 4 g/s = 400 cg/s sampled every 12 ms */
    for (uint32_t t = 0; t < 2000; t += 12) scale_flow_push(&f, t, (int32_t)(t * 400 / 1000));
    int32_t v = scale_flow_cg_per_s(&f);
    TEST_ASSERT_INT32_WITHIN(5, 400, v);
}

void test_flow_zero_when_flat_and_noise_bounded(void)
{
    scale_flow_t f; scale_flow_init(&f, 8, 100);
    rng_t r; rng_seed(&r, 3);
    int32_t worst = 0;
    for (uint32_t t = 0; t < 20000; t += 12) {
        scale_flow_push(&f, t, noisy(&r, 0) / 4);     /* post-smoothing-like noise ~3.5 cg */
        int32_t v = scale_flow_cg_per_s(&f);
        if (t > 2000 && abs(v) > worst) worst = abs(v);
    }
    TEST_ASSERT_TRUE_MESSAGE(worst < 100, "flow noise on a still scale stays under 1 g/s");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_median_rejects_spike);
    RUN_TEST(test_median_even_n_and_fill);
    RUN_TEST(test_smooth_constant_input_is_exact);
    RUN_TEST(test_smooth_reduces_noise);
    RUN_TEST(test_smooth_follows_step_quickly);
    RUN_TEST(test_display_no_flicker_at_boundary);
    RUN_TEST(test_display_moves_on_real_change);
    RUN_TEST(test_stable_detects_rest_and_motion);
    RUN_TEST(test_tare_and_zero_tracking);
    RUN_TEST(test_flow_slope);
    RUN_TEST(test_flow_zero_when_flat_and_noise_bounded);
    return UNITY_END();
}
