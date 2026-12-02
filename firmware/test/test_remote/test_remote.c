#include <stdlib.h>
#include <stdio.h>
#include <unity.h>
#include "scale_remote.h"
#include "trace_gen.h"

void setUp(void) {}
void tearDown(void) {}

typedef struct { scale_brew_t b; scale_chain_t ch; scale_settings_t set; uint32_t t; int32_t cg; } rig_t;

static void feed(rig_t *r, int n)            /* n samples at 12 ms, constant weight */
{
    for (int i = 0; i < n; i++) {
        r->t += 12;
        scale_chain_out_t o = scale_chain_push(&r->ch, r->t, r->cg);
        scale_brew_push(&r->b, r->t, o.net_cg, o.flow_cg_s);
    }
}

static void rig_init(rig_t *r)
{
    scale_chain_cfg_t cfg; scale_chain_default_cfg(&cfg);
    scale_chain_init(&r->ch, &cfg);
    scale_brew_init(&r->b);
    scale_settings_default(&r->set);
    r->t = 1000; r->cg = 0;
}

static scale_remote_result_t send(rig_t *r, scale_cmd_op_t op, uint8_t arg)
{
    scale_cmd_t c = { op, arg };
    return scale_remote_apply(&c, &r->b, &r->ch, &r->set, r->t);
}

void test_tare_zeroes_the_net_weight_and_leaves_the_brew_alone(void)
{
    rig_t r; rig_init(&r);
    scale_brew_set_mode(&r.b, SCALE_MODE_POUR_OVER);
    r.cg = 25000; feed(&r, 300);
    scale_chain_out_t o = scale_chain_push(&r.ch, r.t + 12, r.cg);
    TEST_ASSERT_TRUE(o.net_cg > 24000);
    send(&r, SCALE_CMD_TARE, 0);
    feed(&r, 100);
    o = scale_chain_push(&r.ch, r.t + 12, r.cg);
    TEST_ASSERT_TRUE(abs(o.net_cg) < 30);
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_IDLE, r.b.state);
}

void test_timer_start_from_weigh_mode_switches_to_pour_over(void)
{
    rig_t r; rig_init(&r);
    TEST_ASSERT_EQUAL_INT(SCALE_MODE_WEIGH, r.b.mode);
    send(&r, SCALE_CMD_TIMER_START, 0);
    TEST_ASSERT_EQUAL_INT(SCALE_MODE_POUR_OVER, r.b.mode);
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_RUNNING, r.b.state);
}

void test_start_stop_resume_reset(void)
{
    rig_t r; rig_init(&r);
    scale_brew_set_mode(&r.b, SCALE_MODE_POUR_OVER);
    send(&r, SCALE_CMD_TIMER_START, 0);
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_RUNNING, r.b.state);
    uint32_t t0 = r.t;
    r.t += 5000; feed(&r, 1);
    send(&r, SCALE_CMD_TIMER_START, 0);                           /* already running: no-op */
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_RUNNING, r.b.state);
    send(&r, SCALE_CMD_TIMER_STOP, 0);
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_STOPPED, r.b.state);
    uint32_t el = scale_brew_elapsed_ms(&r.b, r.t);
    TEST_ASSERT_UINT32_WITHIN(100, r.t - t0, el);
    send(&r, SCALE_CMD_TIMER_STOP, 0);                            /* stopping a stopped timer: no-op */
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_STOPPED, r.b.state);
    r.t += 3000;
    send(&r, SCALE_CMD_TIMER_START, 0);                           /* resume */
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_RUNNING, r.b.state);
    TEST_ASSERT_UINT32_WITHIN(50, el, scale_brew_elapsed_ms(&r.b, r.t));   /* the 3 s pause is not counted */
    send(&r, SCALE_CMD_TIMER_RESET, 0);
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_IDLE, r.b.state);
    TEST_ASSERT_EQUAL_UINT32(0, scale_brew_elapsed_ms(&r.b, r.t));
}

void test_stop_from_idle_does_nothing(void)
{
    rig_t r; rig_init(&r);
    scale_brew_set_mode(&r.b, SCALE_MODE_POUR_OVER);
    send(&r, SCALE_CMD_TIMER_STOP, 0);
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_IDLE, r.b.state);
}

void test_start_from_idle_tares_like_button_a(void)
{
    rig_t r; rig_init(&r);
    scale_brew_set_mode(&r.b, SCALE_MODE_POUR_OVER);
    r.cg = 21000; feed(&r, 300);                                  /* a 210 g vessel */
    send(&r, SCALE_CMD_TIMER_START, 0);
    feed(&r, 100);
    scale_chain_out_t o = scale_chain_push(&r.ch, r.t + 12, r.cg);
    TEST_ASSERT_TRUE(abs(o.net_cg) < 30);                         /* the vessel is tared away */
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_RUNNING, r.b.state);
}

void test_espresso_start_records_the_dose(void)
{
    rig_t r; rig_init(&r);
    scale_brew_set_mode(&r.b, SCALE_MODE_ESPRESSO);
    r.cg = 1800; feed(&r, 300);                                   /* 18 g in the basket */
    send(&r, SCALE_CMD_TIMER_START, 0);
    TEST_ASSERT_INT32_WITHIN(20, 1800, r.b.dose_cg);
}

void test_auto_stop_stays_available_after_a_remote_start(void)
{
    rig_t r; rig_init(&r);
    r.set.auto_start = true;
    scale_brew_set_mode(&r.b, SCALE_MODE_POUR_OVER);
    send(&r, SCALE_CMD_TIMER_START, 0);
    TEST_ASSERT_TRUE(r.ch.auto_enabled);                          /* same as pressing A */
    r.set.auto_start = false;
    scale_brew_reset(&r.b); scale_chain_auto_arm(&r.ch, false);
    send(&r, SCALE_CMD_TIMER_START, 0);
    TEST_ASSERT_FALSE(r.ch.auto_enabled);
}

void test_set_mode_and_auto_start(void)
{
    rig_t r; rig_init(&r);
    scale_remote_result_t res = send(&r, SCALE_CMD_SET_MODE, SCALE_MODE_ESPRESSO);
    TEST_ASSERT_FALSE(res.settings_changed);
    TEST_ASSERT_EQUAL_INT(SCALE_MODE_ESPRESSO, r.b.mode);
    send(&r, SCALE_CMD_SET_MODE, 77);                             /* out of range: ignored */
    TEST_ASSERT_EQUAL_INT(SCALE_MODE_ESPRESSO, r.b.mode);

    bool was = r.set.auto_start;
    res = send(&r, SCALE_CMD_SET_AUTO_START, was ? 1 : 0);
    TEST_ASSERT_FALSE(res.settings_changed);                      /* same value: nothing to save */
    res = send(&r, SCALE_CMD_SET_AUTO_START, was ? 0 : 1);
    TEST_ASSERT_TRUE(res.settings_changed);
    TEST_ASSERT_EQUAL(!was, r.set.auto_start);
}

void test_none_is_ignored(void)
{
    rig_t r; rig_init(&r);
    scale_brew_set_mode(&r.b, SCALE_MODE_POUR_OVER);
    scale_remote_result_t res = send(&r, SCALE_CMD_NONE, 0);
    TEST_ASSERT_FALSE(res.settings_changed);
    TEST_ASSERT_EQUAL_INT(SCALE_BREW_IDLE, r.b.state);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_tare_zeroes_the_net_weight_and_leaves_the_brew_alone);
    RUN_TEST(test_timer_start_from_weigh_mode_switches_to_pour_over);
    RUN_TEST(test_start_stop_resume_reset);
    RUN_TEST(test_stop_from_idle_does_nothing);
    RUN_TEST(test_start_from_idle_tares_like_button_a);
    RUN_TEST(test_espresso_start_records_the_dose);
    RUN_TEST(test_auto_stop_stays_available_after_a_remote_start);
    RUN_TEST(test_set_mode_and_auto_start);
    RUN_TEST(test_none_is_ignored);
    return UNITY_END();
}
