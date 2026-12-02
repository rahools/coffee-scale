#include <unity.h>
#include "scale_calib.h"
#include "scale_ui.h"
#include "trace_gen.h"

void setUp(void) {}
void tearDown(void) {}

#define CPK 430000
#define ZERO 120000

static void feed(scale_calib_t *c, rng_t *r, double grams, int n)
{
    for (int i = 0; i < n; i++)
        scale_calib_sample(c, (int32_t)lround(ZERO + grams * CPK / 1000.0 + 60.0 * rng_gauss(r)));
}

void test_full_calibration_recovers_scale_factor(void)
{
    scale_calib_t c; scale_calib_start(&c); rng_t r; rng_seed(&r, 5);
    TEST_ASSERT_EQUAL_INT(SCALE_CAL_EMPTY, c.state);
    TEST_ASSERT_FALSE(scale_calib_event(&c, 1, SCALE_BTN_SHORT));
    TEST_ASSERT_EQUAL_INT(SCALE_CAL_CAPTURE_ZERO, c.state);
    feed(&c, &r, 0, SCALE_CAL_SETTLE_SAMPLES + SCALE_CAL_AVG_SAMPLES);
    TEST_ASSERT_EQUAL_INT(SCALE_CAL_SELECT_MASS, c.state);
    TEST_ASSERT_EQUAL_INT32(500, scale_calib_mass_g(&c));          /* default */
    scale_calib_event(&c, 0, SCALE_BTN_SHORT);                     /* 500 -> 1000 */
    scale_calib_event(&c, 0, SCALE_BTN_SHORT);                     /* -> 100 */
    scale_calib_event(&c, 0, SCALE_BTN_SHORT);                     /* -> 200 */
    TEST_ASSERT_EQUAL_INT32(200, scale_calib_mass_g(&c));
    scale_calib_event(&c, 1, SCALE_BTN_SHORT);
    feed(&c, &r, 200, SCALE_CAL_SETTLE_SAMPLES + SCALE_CAL_AVG_SAMPLES);
    TEST_ASSERT_EQUAL_INT(SCALE_CAL_DONE, c.state);
    TEST_ASSERT_INT32_WITHIN(1000, CPK, c.result.counts_per_kg);   /* 0.25 % */
    TEST_ASSERT_INT32_WITHIN(20, ZERO, c.result.offset);
    TEST_ASSERT_TRUE(scale_calib_event(&c, 0, SCALE_BTN_SHORT));   /* dismiss */
    TEST_ASSERT_EQUAL_INT(SCALE_CAL_IDLE, c.state);
    /* the result must read back the right weight */
    int32_t cg = scale_raw_to_cg(&c.result, (int32_t)(ZERO + 350.0 * CPK / 1000.0));
    TEST_ASSERT_INT32_WITHIN(60, 35000, cg);
}

void test_motion_during_capture_restarts_it(void)
{
    scale_calib_t c; scale_calib_start(&c); rng_t r; rng_seed(&r, 6);
    scale_calib_event(&c, 1, SCALE_BTN_SHORT);
    feed(&c, &r, 0, 100);
    feed(&c, &r, 50, 5);                      /* somebody pushes the platform: 21 kcounts jump */
    TEST_ASSERT_TRUE(c.restarts >= 1);
    feed(&c, &r, 0, SCALE_CAL_SETTLE_SAMPLES + SCALE_CAL_AVG_SAMPLES + 5);
    TEST_ASSERT_EQUAL_INT(SCALE_CAL_SELECT_MASS, c.state);
}

void test_wrong_mass_or_dead_cell_fails(void)
{
    scale_calib_t c; scale_calib_start(&c); rng_t r; rng_seed(&r, 7);
    scale_calib_event(&c, 1, SCALE_BTN_SHORT);
    feed(&c, &r, 0, 200);
    scale_calib_event(&c, 1, SCALE_BTN_SHORT);
    feed(&c, &r, 0.0, 200);                   /* nothing placed: no change in counts */
    TEST_ASSERT_EQUAL_INT(SCALE_CAL_FAILED, c.state);
}

void test_cancel_from_any_step(void)
{
    scale_calib_t c; scale_calib_start(&c);
    TEST_ASSERT_TRUE(scale_calib_event(&c, 1, SCALE_BTN_LONG));
    TEST_ASSERT_EQUAL_INT(SCALE_CAL_IDLE, c.state);
}

void test_calibration_screens_render(void)
{
    scale_ui_model_t m = {0}; m.battery_pct = 50; m.cal_mass_g = 500; m.cal_progress_pct = 60;
    for (int s = SCALE_CAL_EMPTY; s <= SCALE_CAL_FAILED; s++) {
        m.cal_state = (scale_calib_state_t)s;
        scale_fb_t fb; scale_ui_render(&fb, &m);
        int lit = 0; for (int y = 0; y < GFX_H; y++) for (int x = 0; x < GFX_W; x++) lit += scale_fb_get(&fb, x, y);
        TEST_ASSERT_TRUE(lit > 100);
    }
    TEST_ASSERT_TRUE(scale_fb_text_width("B:OK  HOLD B:CANCEL", 1) <= GFX_W);
    TEST_ASSERT_TRUE(scale_fb_text_width("CHECK MASS AND WIRING", 1) <= GFX_W);
    TEST_ASSERT_TRUE(scale_fb_text_width("HOLD STILL", 2) <= GFX_W);
    TEST_ASSERT_TRUE(scale_fb_text_width("FAILED", 3) <= GFX_W);
    TEST_ASSERT_TRUE(scale_fb_text_width("1000 G", 3) <= GFX_W);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_full_calibration_recovers_scale_factor);
    RUN_TEST(test_motion_during_capture_restarts_it);
    RUN_TEST(test_wrong_mass_or_dead_cell_fails);
    RUN_TEST(test_cancel_from_any_step);
    RUN_TEST(test_calibration_screens_render);
    return UNITY_END();
}
