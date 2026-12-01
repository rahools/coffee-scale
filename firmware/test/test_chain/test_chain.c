#include <unity.h>
#include <stdio.h>
#include <stdlib.h>
#include "scale_chain.h"
#include "trace_gen.h"

void setUp(void) {}
void tearDown(void) {}

/* A scenario is a function: true weight in cg at time t_ms. */
typedef double (*scenario_fn)(uint32_t t_ms);

typedef struct { int starts, stops; int32_t start_ms, stop_ms, event_ms; int32_t final_shown; int shown_changes_rest; } result_t;

static result_t run(scenario_fn fn, uint32_t duration_ms, uint32_t arm_at_ms, uint32_t seed)
{
    scale_chain_t c; scale_chain_cfg_t cfg; scale_chain_default_cfg(&cfg); scale_chain_init(&c, &cfg);
    rng_t r; rng_seed(&r, seed);
    result_t res = {0, 0, -1, -1, -1, 0, 0};
    bool armed = false;
    int32_t prev_shown = 0; bool have_prev = false;
    for (uint32_t t = 0; t < duration_ms; t += SAMPLE_MS) {
        if (!armed && t >= arm_at_ms) { scale_chain_tare(&c); scale_chain_auto_arm(&c, true); armed = true; }
        scale_chain_out_t o = scale_chain_push(&c, t, noisy(&r, fn(t)));
        if (o.event == SCALE_AUTO_EVENT_START) { res.starts++; res.event_ms = (int32_t)t; res.start_ms = (int32_t)scale_auto_start_ms(&c.autod); }
        if (o.event == SCALE_AUTO_EVENT_STOP)  { res.stops++;  res.stop_ms = (int32_t)t; }
        if (have_prev && o.shown_cg != prev_shown && t > 4000 && t < arm_at_ms) res.shown_changes_rest++;
        prev_shown = o.shown_cg; have_prev = true;
        res.final_shown = o.shown_cg;
    }
    return res;
}

/* ---- scenarios ---- */
static double sc_rest(uint32_t t) { (void)t; return 30000.0; }           /* 300 g dripper+server resting */

/* Pour 4 g/s from 5 s to 35 s, then rest. Gross = 300 g + water. */
static double sc_pour(uint32_t t)
{
    double w = 30000.0;
    if (t > 5000) { double s = (t < 35000 ? t : 35000) - 5000; w += s * 0.4; }   /* 400 cg/s = 0.4 cg/ms */
    return w;
}

/* A 3 g bump (hand knock) lasting 80 ms at 10 s, nothing else. */
static double sc_bump(uint32_t t) { return 30000.0 + ((t >= 10000 && t < 10080) ? 300.0 : 0.0); }

/* A 400 g kettle placed at 10 s, stays. */
static double sc_kettle(uint32_t t)
{
    if (t < 10000) return 30000.0;
    double s = (double)(t - 10000);
    double ramp = s < 60 ? s / 60.0 : 1.0;     /* placed over 60 ms */
    return 30000.0 + 40000.0 * ramp;
}

/* Slow thermal drift of 0.2 g over 60 s */
static double sc_drift(uint32_t t) { return 30000.0 + 20.0 * ((double)t / 60000.0); }

void test_rest_display_is_steady(void)
{
    result_t r = run(sc_rest, 60000, 40000, 11);
    TEST_ASSERT_TRUE_MESSAGE(r.shown_changes_rest <= 2, "display must not flicker at rest");
    TEST_ASSERT_EQUAL_INT(0, r.starts);
}

void test_pour_starts_once_and_stops_once(void)
{
    result_t r = run(sc_pour, 60000, 2000, 21);
    char m[80];
    snprintf(m, sizeof m, "starts=%d stops=%d start_ms=%d (event %d) stop_ms=%d", r.starts, r.stops, (int)r.start_ms, (int)r.event_ms, (int)r.stop_ms);
    TEST_MESSAGE(m);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, r.starts, m);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, r.stops, m);
    TEST_ASSERT_TRUE_MESSAGE(r.start_ms >= 5000 && r.start_ms < 5400, "back-dated start within 0.4 s of first water");
    TEST_ASSERT_TRUE_MESSAGE(r.stop_ms >= 35000 && r.stop_ms < 40500, "stop about 3 s after the pour ends");
}

void test_final_reading_matches_poured_weight(void)
{
    result_t r = run(sc_pour, 60000, 2000, 22);
    /* poured 30 s x 4 g/s = 120 g -> 1200 cg shown within 0.2 g */
    TEST_ASSERT_INT32_WITHIN(20, 12000, r.final_shown);
}

void test_bump_does_not_start(void)
{
    result_t r = run(sc_bump, 30000, 2000, 31);
    TEST_ASSERT_EQUAL_INT(0, r.starts);
}

void test_kettle_placement_does_not_start(void)
{
    result_t r = run(sc_kettle, 40000, 2000, 41);
    TEST_ASSERT_EQUAL_INT(0, r.starts);
}

void test_slow_drift_does_not_start_and_is_tracked(void)
{
    result_t r = run(sc_drift, 90000, 2000, 51);
    TEST_ASSERT_EQUAL_INT(0, r.starts);
    TEST_ASSERT_EQUAL_INT32(0, r.final_shown);   /* zero tracking absorbs 0.2 g drift */
}

void test_tare_zeroes_display(void)
{
    scale_chain_t c; scale_chain_cfg_t cfg; scale_chain_default_cfg(&cfg); scale_chain_init(&c, &cfg);
    rng_t r; rng_seed(&r, 5);
    scale_chain_out_t o = {0};
    for (uint32_t t = 0; t < 3000; t += SAMPLE_MS) o = scale_chain_push(&c, t, noisy(&r, 45000));
    TEST_ASSERT_INT32_WITHIN(10, 45000, o.shown_cg);
    scale_chain_tare(&c);
    for (uint32_t t = 3000; t < 5000; t += SAMPLE_MS) o = scale_chain_push(&c, t, noisy(&r, 45000));
    TEST_ASSERT_INT32_WITHIN(10, 0, o.shown_cg);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rest_display_is_steady);
    RUN_TEST(test_pour_starts_once_and_stops_once);
    RUN_TEST(test_final_reading_matches_poured_weight);
    RUN_TEST(test_bump_does_not_start);
    RUN_TEST(test_kettle_placement_does_not_start);
    RUN_TEST(test_slow_drift_does_not_start_and_is_tracked);
    RUN_TEST(test_tare_zeroes_display);
    return UNITY_END();
}
