#include <unity.h>
#include <stdio.h>
#include <string.h>
#include "scale_button.h"
#include "scale_battery.h"
#include "scale_brew.h"
#include "scale_menu.h"
#include "scale_chain.h"
#include "trace_gen.h"

void setUp(void) {}
void tearDown(void) {}

/* ---------- button ---------- */
static scale_btn_event_t press(scale_button_t *b, uint32_t t0, uint32_t hold_ms, uint32_t *t_end, int *n_events, scale_btn_event_t *last)
{
    scale_btn_event_t ev, got = SCALE_BTN_NONE;
    *n_events = 0;
    uint32_t t = t0;
    for (; t < t0 + hold_ms; t += 5) { ev = scale_button_update(b, t, true);  if (ev) { got = ev; (*n_events)++; } }
    for (; t < t0 + hold_ms + 100; t += 5) { ev = scale_button_update(b, t, false); if (ev) { got = ev; (*n_events)++; } }
    *t_end = t; *last = got;
    return got;
}

void test_button_short_and_long(void)
{
    scale_button_t b; scale_button_init(&b, 20, 700);
    uint32_t t; int n; scale_btn_event_t last;
    press(&b, 100, 150, &t, &n, &last);
    TEST_ASSERT_EQUAL_INT(SCALE_BTN_SHORT, last); TEST_ASSERT_EQUAL_INT(1, n);
    press(&b, t, 1200, &t, &n, &last);
    TEST_ASSERT_EQUAL_INT(SCALE_BTN_LONG, last);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, n, "long press gives exactly one event, no SHORT on release");
}

void test_button_ignores_bounce_and_glitch(void)
{
    scale_button_t b; scale_button_init(&b, 20, 700);
    int events = 0;
    /* contact bounce: 3 ms flips for 12 ms, then settles released: nothing */
    for (uint32_t t = 0; t < 12; t++) if (scale_button_update(&b, t, (t / 3) & 1)) events++;
    for (uint32_t t = 12; t < 200; t++) if (scale_button_update(&b, t, false)) events++;
    TEST_ASSERT_EQUAL_INT(0, events);
    /* a real press with bounce at press and release still gives one SHORT */
    int shorts = 0;
    for (uint32_t t = 300; t < 600; t++) {
        bool down = (t < 306) ? ((t / 2) & 1) : (t < 500);
        if (t >= 500 && t < 506) down = (t / 2) & 1;
        if (scale_button_update(&b, t, down) == SCALE_BTN_SHORT) shorts++;
    }
    TEST_ASSERT_EQUAL_INT(1, shorts);
}

/* ---------- battery ---------- */
void test_battery_curve(void)
{
    TEST_ASSERT_EQUAL_INT32(100, scale_batt_percent(4200));
    TEST_ASSERT_EQUAL_INT32(100, scale_batt_percent(4300));
    TEST_ASSERT_EQUAL_INT32(0, scale_batt_percent(3200));
    TEST_ASSERT_EQUAL_INT32(50, scale_batt_percent(3840));
    int32_t prev = 101;
    for (int mv = 4200; mv >= 3200; mv -= 10) {
        int32_t p = scale_batt_percent(mv);
        TEST_ASSERT_TRUE_MESSAGE(p <= prev, "percent must not rise as voltage falls");
        prev = p;
    }
    TEST_ASSERT_EQUAL_INT32(3800, scale_batt_mv_from_pin(1900, 2, 1));
}

void test_battery_flags_have_hysteresis(void)
{
    scale_batt_t b; scale_batt_init(&b, 4);
    for (int i = 0; i < 8; i++) scale_batt_push(&b, 3700);   /* ~12 % */
    TEST_ASSERT_TRUE(b.low); TEST_ASSERT_FALSE(b.critical);
    for (int i = 0; i < 8; i++) scale_batt_push(&b, 3720);   /* 17 %: still low (clears above 20 %) */
    TEST_ASSERT_TRUE(b.low);
    for (int i = 0; i < 8; i++) scale_batt_push(&b, 3760);   /* 27 % */
    TEST_ASSERT_FALSE(b.low);
    for (int i = 0; i < 8; i++) scale_batt_push(&b, 3290);
    TEST_ASSERT_TRUE(b.critical);
    for (int i = 0; i < 8; i++) scale_batt_push(&b, 3350);   /* inside the hysteresis band */
    TEST_ASSERT_TRUE(b.critical);
    for (int i = 0; i < 8; i++) scale_batt_push(&b, 3500);
    TEST_ASSERT_FALSE(b.critical);
}

/* ---------- brew session ---------- */
void test_brew_button_flow_with_resume(void)
{
    scale_brew_t b; scale_brew_init(&b);
    scale_brew_set_mode(&b, SCALE_MODE_POUR_OVER);
    TEST_ASSERT_EQUAL_INT(SCALE_ACT_TARE, scale_brew_press_a(&b, 1000, 0));   /* idle -> armed */
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_ARMED, b.state);
    scale_brew_press_a(&b, 2000, 0);                                          /* start */
    scale_brew_press_a(&b, 12000, 0);                                         /* stop after 10 s */
    TEST_ASSERT_EQUAL_UINT32(10000, scale_brew_elapsed_ms(&b, 99999));
    scale_brew_press_a(&b, 20000, 0);                                         /* resume */
    TEST_ASSERT_EQUAL_UINT32(15000, scale_brew_elapsed_ms(&b, 25000));        /* 10 s + 5 s, the pause is excluded */
    scale_brew_press_a(&b, 25000, 0);
    scale_brew_reset(&b);
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_IDLE, b.state);
    TEST_ASSERT_EQUAL_UINT32(0, scale_brew_elapsed_ms(&b, 30000));
}

void test_weigh_mode_always_tares(void)
{
    scale_brew_t b; scale_brew_init(&b);
    for (int i = 0; i < 3; i++) TEST_ASSERT_EQUAL_INT(SCALE_ACT_TARE, scale_brew_press_a(&b, (uint32_t)i * 100, 0));
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_IDLE, b.state);
}

void test_mode_cycle(void)
{
    scale_brew_t b; scale_brew_init(&b);
    TEST_ASSERT_EQUAL_INT(SCALE_MODE_POUR_OVER, scale_brew_next_mode(&b));
    TEST_ASSERT_EQUAL_INT(SCALE_MODE_ESPRESSO, scale_brew_next_mode(&b));
    TEST_ASSERT_EQUAL_INT(SCALE_MODE_WEIGH, scale_brew_next_mode(&b));
}

void test_espresso_dose_ratio_and_summary(void)
{
    scale_brew_t b; scale_brew_init(&b);
    scale_brew_set_mode(&b, SCALE_MODE_ESPRESSO);
    scale_brew_press_a(&b, 0, 1800);                      /* 18.00 g of beans on the scale, then tare */
    TEST_ASSERT_EQUAL_INT32(1800, b.dose_cg);
    TEST_ASSERT_TRUE(scale_brew_auto_start(&b, 1000));
    for (uint32_t t = 1000; t <= 26000; t += 100) scale_brew_push(&b, t, (int32_t)((t - 1000) * 3600 / 25000), 144);   /* 36 g in 25 s */
    TEST_ASSERT_TRUE(scale_brew_auto_stop(&b, 26000));
    scale_brew_summary_t s; scale_brew_summary(&b, 30000, &s);
    TEST_ASSERT_INT32_WITHIN(5, 3600, s.yield_cg);
    TEST_ASSERT_EQUAL_UINT32(25000, s.duration_ms);
    TEST_ASSERT_INT32_WITHIN(5, 200, s.ratio_x100);       /* 1:2.0 */
    TEST_ASSERT_INT32_WITHIN(3, 144, s.avg_flow_cg_s);
    TEST_ASSERT_EQUAL_INT32(144, s.peak_flow_cg_s);
}

void test_brew_log_decimates_instead_of_overflowing(void)
{
    scale_brew_t b; scale_brew_init(&b);
    scale_brew_set_mode(&b, SCALE_MODE_POUR_OVER);
    scale_brew_press_a(&b, 0, 0);
    scale_brew_press_a(&b, 0, 0);
    for (uint32_t t = 0; t < 1500000; t += 100) scale_brew_push(&b, t, (int32_t)(t / 100), 0);   /* 25 min */
    TEST_ASSERT_TRUE(b.log_n <= SCALE_BREW_LOG_MAX);
    TEST_ASSERT_TRUE(b.log_n > SCALE_BREW_LOG_MAX / 2);
    TEST_ASSERT_TRUE(b.log[b.log_n - 1].t_ms > 1400000);   /* the end of the brew is still covered */
    for (uint16_t i = 1; i < b.log_n; i++) TEST_ASSERT_TRUE(b.log[i].t_ms > b.log[i - 1].t_ms);
}

void test_auto_stop_is_back_dated_to_end_of_flow(void)
{
    scale_chain_t c; scale_chain_cfg_t cfg; scale_chain_default_cfg(&cfg); scale_chain_init(&c, &cfg);
    scale_brew_t b; scale_brew_init(&b);
    scale_brew_set_mode(&b, SCALE_MODE_POUR_OVER);
    rng_t r; rng_seed(&r, 77);
    bool armed = false; uint32_t start_ms = 0, stop_ms = 0;
    for (uint32_t t = 0; t < 60000; t += SAMPLE_MS) {
        if (!armed && t >= 2000) {
            if (scale_brew_press_a(&b, t, 0) == SCALE_ACT_TARE) scale_chain_tare(&c);
            scale_chain_auto_arm(&c, true);
            armed = true;
        }
        double w = 30000.0 + (t > 5000 ? 0.4 * ((t < 35000 ? t : 35000) - 5000) : 0);
        scale_chain_out_t o = scale_chain_push(&c, t, noisy(&r, w));
        if (o.event == SCALE_AUTO_EVENT_START) { start_ms = scale_auto_start_ms(&c.autod); scale_brew_auto_start(&b, start_ms); }
        if (o.event == SCALE_AUTO_EVENT_STOP)  { stop_ms = scale_auto_stop_ms(&c.autod);   scale_brew_auto_stop(&b, stop_ms); }
        scale_brew_push(&b, t, o.net_cg, o.flow_cg_s);
    }
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_STOPPED, b.state);
    scale_brew_summary_t s; scale_brew_summary(&b, 60000, &s);
    char m[80]; snprintf(m, sizeof m, "duration %lu ms (pour was 30 s)", (unsigned long)s.duration_ms);
    TEST_MESSAGE(m);
    TEST_ASSERT_UINT32_WITHIN(1500, 30000, s.duration_ms);   /* timer reflects the 30 s pour, not the 3 s hold */
    TEST_ASSERT_INT32_WITHIN(30, 12000, s.yield_cg);
}

/* ---------- menu ---------- */
void test_menu_navigation_and_values(void)
{
    scale_settings_t s; scale_settings_default(&s);
    scale_menu_t m; scale_menu_open(&m);
    char buf[16];
    TEST_ASSERT_EQUAL_INT(SCALE_MENU_AUTO_START, m.item);
    TEST_ASSERT_EQUAL_INT(SCALE_MENU_CHANGED, scale_menu_event(&m, &s, 0, SCALE_BTN_SHORT));
    TEST_ASSERT_FALSE(s.auto_start);
    scale_menu_event(&m, &s, 1, SCALE_BTN_SHORT);
    TEST_ASSERT_EQUAL_INT(SCALE_MENU_AUTO_OFF, m.item);
    scale_menu_item_value(&s, m.item, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("5 MIN", buf);
    scale_menu_event(&m, &s, 0, SCALE_BTN_SHORT);
    scale_menu_item_value(&s, m.item, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("10 MIN", buf);
    scale_menu_event(&m, &s, 0, SCALE_BTN_SHORT);             /* wraps */
    scale_menu_item_value(&s, m.item, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("1 MIN", buf);
    for (int i = 0; i < 3; i++) scale_menu_event(&m, &s, 1, SCALE_BTN_SHORT);
    TEST_ASSERT_EQUAL_INT(SCALE_MENU_CALIBRATE, m.item);
    TEST_ASSERT_EQUAL_INT(SCALE_MENU_DO_CALIBRATE, scale_menu_event(&m, &s, 0, SCALE_BTN_SHORT));
    scale_menu_event(&m, &s, 1, SCALE_BTN_SHORT);
    TEST_ASSERT_EQUAL_INT(SCALE_MENU_EXIT, m.item);
    TEST_ASSERT_EQUAL_INT(SCALE_MENU_CLOSE, scale_menu_event(&m, &s, 0, SCALE_BTN_SHORT));
    TEST_ASSERT_EQUAL_INT(SCALE_MENU_CLOSE, scale_menu_event(&m, &s, 1, SCALE_BTN_LONG));   /* B long exits from anywhere */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_button_short_and_long);
    RUN_TEST(test_button_ignores_bounce_and_glitch);
    RUN_TEST(test_battery_curve);
    RUN_TEST(test_battery_flags_have_hysteresis);
    RUN_TEST(test_brew_button_flow_with_resume);
    RUN_TEST(test_weigh_mode_always_tares);
    RUN_TEST(test_mode_cycle);
    RUN_TEST(test_espresso_dose_ratio_and_summary);
    RUN_TEST(test_brew_log_decimates_instead_of_overflowing);
    RUN_TEST(test_auto_stop_is_back_dated_to_end_of_flow);
    RUN_TEST(test_menu_navigation_and_values);
    return UNITY_END();
}
