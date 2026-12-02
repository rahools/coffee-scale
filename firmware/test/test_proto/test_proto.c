#include <stdlib.h>
#include <stdio.h>
#include <unity.h>
#include <string.h>
#include "scale_proto.h"

void setUp(void) {}
void tearDown(void) {}

static void hex(const uint8_t *p, size_t n, char *out)
{
    for (size_t i = 0; i < n; i++) sprintf(out + 2 * i, "%02X", p[i]);
}

void test_live_roundtrip_and_golden_bytes(void)
{
    scale_live_t l = { .seq = 7, .flags = SCALE_LIVE_F_STABLE, .mode = SCALE_MODE_POUR_OVER, .state = SCALE_BREW_RUNNING,
                       .weight_cg = -1234, .flow_cg_s = 345, .elapsed_ms = 65432, .battery_pct = 88 };
    uint8_t b[SCALE_LIVE_LEN]; char h[64];
    scale_live_encode(&l, b); hex(b, sizeof b, h);
    TEST_ASSERT_EQUAL_STRING("07010102" "2EFBFFFF" "5901" "98FF0000" "5800", h);   /* little-endian, see docs/protocol.md */
    scale_live_t d;
    TEST_ASSERT_TRUE(scale_live_decode(b, sizeof b, &d));
    TEST_ASSERT_EQUAL_INT32(-1234, d.weight_cg);
    TEST_ASSERT_EQUAL_INT16(345, d.flow_cg_s);
    TEST_ASSERT_EQUAL_UINT32(65432, d.elapsed_ms);
    TEST_ASSERT_EQUAL_UINT8(88, d.battery_pct);
    TEST_ASSERT_FALSE(scale_live_decode(b, SCALE_LIVE_LEN - 1, &d));
}

void test_state_and_summary_roundtrip(void)
{
    scale_state_t s = { .version = 1, .mode = 2, .state = 3, .battery_pct = 55, .flags = SCALE_STATE_F_AUTO_START | SCALE_STATE_F_BATT_LOW,
                        .battery_mv = 3712, .dose_cg = 1800 };
    uint8_t b[SCALE_STATE_LEN]; char h[64];
    scale_state_encode(&s, b); hex(b, sizeof b, h);
    TEST_ASSERT_EQUAL_STRING("01020337" "09" "800E" "08070000", h);
    scale_state_t d;
    TEST_ASSERT_TRUE(scale_state_decode(b, sizeof b, &d));
    TEST_ASSERT_EQUAL_UINT16(3712, d.battery_mv);
    TEST_ASSERT_EQUAL_INT32(1800, d.dose_cg);

    scale_brew_summary_t bs = { .yield_cg = 3650, .duration_ms = 28500, .avg_flow_cg_s = 128, .peak_flow_cg_s = 700, .dose_cg = 1800, .ratio_x100 = 203 };
    scale_summary_wire_t w, w2; uint8_t sb[SCALE_SUMMARY_LEN];
    scale_summary_to_wire(&bs, 240, &w);
    scale_summary_encode(&w, sb);
    TEST_ASSERT_TRUE(scale_summary_decode(sb, sizeof sb, &w2));
    TEST_ASSERT_EQUAL_INT32(3650, w2.yield_cg);
    TEST_ASSERT_EQUAL_UINT32(28500, w2.duration_ms);
    TEST_ASSERT_EQUAL_INT32(1800, w2.dose_cg);
    TEST_ASSERT_EQUAL_INT16(203, w2.ratio_x100);
    TEST_ASSERT_EQUAL_UINT16(240, w2.n_points);
    /* values that do not fit 16 bits saturate, they do not wrap */
    bs.peak_flow_cg_s = 100000; bs.ratio_x100 = -100000;
    scale_summary_to_wire(&bs, 0, &w);
    TEST_ASSERT_EQUAL_INT16(32767, w.peak_flow_cg_s);
    TEST_ASSERT_EQUAL_INT16(-32768, w.ratio_x100);
}

void test_command_parse_validates_everything(void)
{
    scale_cmd_t c;
    const uint8_t tare[] = {1}, start[] = {2}, stop[] = {3}, reset[] = {4}, mode[] = {5, 2}, as[] = {6, 1};
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_OK, scale_cmd_parse(tare, 1, &c));  TEST_ASSERT_EQUAL_INT(SCALE_CMD_TARE, c.op);
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_OK, scale_cmd_parse(start, 1, &c)); TEST_ASSERT_EQUAL_INT(SCALE_CMD_TIMER_START, c.op);
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_OK, scale_cmd_parse(stop, 1, &c));  TEST_ASSERT_EQUAL_INT(SCALE_CMD_TIMER_STOP, c.op);
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_OK, scale_cmd_parse(reset, 1, &c)); TEST_ASSERT_EQUAL_INT(SCALE_CMD_TIMER_RESET, c.op);
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_OK, scale_cmd_parse(mode, 2, &c));  TEST_ASSERT_EQUAL_UINT8(2, c.arg);
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_OK, scale_cmd_parse(as, 2, &c));    TEST_ASSERT_EQUAL_UINT8(1, c.arg);
    const uint8_t empty[] = {0}, unknown[] = {99}, longtare[] = {1, 0}, shortmode[] = {5}, badmode[] = {5, 3}, badas[] = {6, 2};
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_ERR_LEN, scale_cmd_parse(empty, 0, &c));
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_ERR_OP, scale_cmd_parse(unknown, 1, &c));
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_ERR_OP, scale_cmd_parse(empty, 1, &c));       /* op 0 is not a command */
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_ERR_LEN, scale_cmd_parse(longtare, 2, &c));
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_ERR_LEN, scale_cmd_parse(shortmode, 1, &c));
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_ERR_ARG, scale_cmd_parse(badmode, 2, &c));
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_ERR_ARG, scale_cmd_parse(badas, 2, &c));
    /* encode -> parse is the identity */
    scale_cmd_t in = { SCALE_CMD_SET_MODE, 1 }, out; uint8_t b[2];
    size_t n = scale_cmd_encode(&in, b);
    TEST_ASSERT_EQUAL_INT(SCALE_PROTO_OK, scale_cmd_parse(b, n, &out));
    TEST_ASSERT_EQUAL_INT(SCALE_CMD_SET_MODE, out.op);
    TEST_ASSERT_EQUAL_UINT8(1, out.arg);
}

/* Vectors from Decent's API doc. The doc's "03CE 1B93 0000 5E" line has a typo: 03^CE^1B^93 is 0x45. */
void test_decent_weight_vectors(void)
{
    static const struct { int32_t cg; bool stable; const char *want; } v[] = {
        { 0,      true,  "03CE00000000CD" },
        { 1010,   true,  "03CE006500" "00A8" },
        { 19400,  true,  "03CE079400" "005E" },
        { 70590,  true,  "03CE1B9300" "0045" },
        { 111800, true,  "03CE2BAC00" "004A" },
        { 1010,   false, "03CA006500" "00AC" },
    };
    for (unsigned i = 0; i < sizeof v / sizeof v[0]; i++) {
        uint8_t b[SCALE_DECENT_LEN]; char h[32];
        scale_decent_weight(b, v[i].cg, v[i].stable); hex(b, 7, h);
        TEST_ASSERT_EQUAL_STRING(v[i].want, h);
    }
}

void test_decent_weight_rounding_negative_and_saturation(void)
{
    uint8_t b[SCALE_DECENT_LEN];
    scale_decent_weight(b, 1004, true);  TEST_ASSERT_EQUAL_INT(100, (int16_t)((b[2] << 8) | b[3]));    /* 10.04 -> 10.0 */
    scale_decent_weight(b, 1005, true);  TEST_ASSERT_EQUAL_INT(101, (int16_t)((b[2] << 8) | b[3]));    /* 10.05 -> 10.1 */
    scale_decent_weight(b, -1005, true); TEST_ASSERT_EQUAL_INT(-101, (int16_t)((b[2] << 8) | b[3]));
    scale_decent_weight(b, -3, true);    TEST_ASSERT_EQUAL_INT(0, (int16_t)((b[2] << 8) | b[3]));
    scale_decent_weight(b, 5000000, true); TEST_ASSERT_EQUAL_INT(32767, (int16_t)((b[2] << 8) | b[3]));
    scale_decent_weight(b, -5000000, true); TEST_ASSERT_EQUAL_INT(-32768, (int16_t)((b[2] << 8) | b[3]));
    TEST_ASSERT_EQUAL_UINT8(scale_decent_xor(b, 6), b[6]);
}

void test_decent_commands(void)
{
    const uint8_t tare1[] = {0x03,0x0F,0x00,0x00,0x00,0x01,0x0D}, tare0[] = {0x03,0x0F,0x00,0x00,0x00,0x00,0x0C};
    const uint8_t tare_bad_xor[] = {0x03,0x0F,0x00,0x00,0x00,0x01,0x0E};          /* the doc's command table has this typo */
    const uint8_t start[] = {0x03,0x0B,0x03,0x00,0x00,0x00,0x0B}, stop[] = {0x03,0x0B,0x00,0x00,0x00,0x00,0x08};
    const uint8_t zero[] = {0x03,0x0B,0x02,0x00,0x00,0x00,0x0A};
    const uint8_t led_on[] = {0x03,0x0A,0x01,0x01,0x00,0x01,0x08}, led_off[] = {0x03,0x0A,0x00,0x00,0x00,0x00,0x09};
    const uint8_t beat[] = {0x03,0x0A,0x03,0xFF,0xFF,0x00,0x0A}, off[] = {0x03,0x0A,0x02,0x00,0x00,0x00,0x0B};
    TEST_ASSERT_EQUAL_UINT8(0x0D, scale_decent_xor(tare1, 6));
    TEST_ASSERT_EQUAL_UINT8(0x0B, scale_decent_xor(start, 6));
    TEST_ASSERT_EQUAL_UINT8(0x0A, scale_decent_xor(zero, 6));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_TARE, scale_decent_parse(tare1, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_TARE, scale_decent_parse(tare0, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_TARE, scale_decent_parse(tare_bad_xor, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_TIMER_START, scale_decent_parse(start, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_TIMER_STOP, scale_decent_parse(stop, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_TIMER_ZERO, scale_decent_parse(zero, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_LED, scale_decent_parse(led_on, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_LED, scale_decent_parse(led_off, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_HEARTBEAT, scale_decent_parse(beat, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_POWER_OFF, scale_decent_parse(off, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_INVALID, scale_decent_parse(tare1, 6));    /* too short */
    const uint8_t wrong_model[] = {0x04,0x0F,0,0,0,0,0x0B}, wrong_type[] = {0x03,0x77,0,0,0,0,0x74}, bad_timer[] = {0x03,0x0B,0x09,0,0,0,0};
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_INVALID, scale_decent_parse(wrong_model, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_INVALID, scale_decent_parse(wrong_type, 7));
    TEST_ASSERT_EQUAL_INT(SCALE_DECENT_INVALID, scale_decent_parse(bad_timer, 7));

    scale_cmd_t c;
    TEST_ASSERT_TRUE(scale_decent_to_cmd(SCALE_DECENT_TARE, &c));        TEST_ASSERT_EQUAL_INT(SCALE_CMD_TARE, c.op);
    TEST_ASSERT_TRUE(scale_decent_to_cmd(SCALE_DECENT_TIMER_START, &c)); TEST_ASSERT_EQUAL_INT(SCALE_CMD_TIMER_START, c.op);
    TEST_ASSERT_TRUE(scale_decent_to_cmd(SCALE_DECENT_TIMER_STOP, &c));  TEST_ASSERT_EQUAL_INT(SCALE_CMD_TIMER_STOP, c.op);
    TEST_ASSERT_TRUE(scale_decent_to_cmd(SCALE_DECENT_TIMER_ZERO, &c));  TEST_ASSERT_EQUAL_INT(SCALE_CMD_TIMER_RESET, c.op);
    TEST_ASSERT_FALSE(scale_decent_to_cmd(SCALE_DECENT_LED, &c));
    TEST_ASSERT_FALSE(scale_decent_to_cmd(SCALE_DECENT_HEARTBEAT, &c));
    TEST_ASSERT_FALSE(scale_decent_to_cmd(SCALE_DECENT_POWER_OFF, &c));    /* never powers the scale off remotely */
    TEST_ASSERT_FALSE(scale_decent_to_cmd(SCALE_DECENT_INVALID, &c));

    uint8_t ack[SCALE_DECENT_LEN]; char h[32];
    scale_decent_tare_ack(ack, 5); hex(ack, 7, h);
    TEST_ASSERT_EQUAL_STRING("030F050000FE" "F7", h);
}

void test_pace_active_idle_and_change(void)
{
    scale_pace_t p; memset(&p, 0, sizeof p);
    TEST_ASSERT_TRUE(scale_pace_due(&p, 1000, 0, false, 0));          /* first frame always goes */
    TEST_ASSERT_FALSE(scale_pace_due(&p, 1100, 0, false, 0));         /* idle: once a second */
    TEST_ASSERT_FALSE(scale_pace_due(&p, 1900, 0, false, 0));
    TEST_ASSERT_TRUE(scale_pace_due(&p, 2000, 0, false, 0));
    TEST_ASSERT_FALSE(scale_pace_due(&p, 2050, 0, true, 0));          /* active: 100 ms */
    TEST_ASSERT_TRUE(scale_pace_due(&p, 2100, 0, true, 0));
    TEST_ASSERT_FALSE(scale_pace_due(&p, 2150, 0, false, 0));
    TEST_ASSERT_TRUE(scale_pace_due(&p, 2200, 5, false, 0));          /* 0.05 g change counts as active */
    TEST_ASSERT_FALSE(scale_pace_due(&p, 2300, 7, false, 0));         /* small drift does not */
    TEST_ASSERT_TRUE(scale_pace_due(&p, 3200, 7, false, 0));
    /* fixed interval ignores activity (Decent stream is always 10 Hz) */
    scale_pace_t q; memset(&q, 0, sizeof q);
    TEST_ASSERT_TRUE(scale_pace_due(&q, 0, 0, false, 100));
    TEST_ASSERT_FALSE(scale_pace_due(&q, 99, 0, false, 100));
    TEST_ASSERT_TRUE(scale_pace_due(&q, 100, 0, false, 100));
    /* the millisecond clock wraps */
    scale_pace_t w = { .last_ms = 0xFFFFFFF0u, .last_cg = 0, .sent_any = true };
    TEST_ASSERT_FALSE(scale_pace_due(&w, 0x10u, 0, true, 0));         /* 32 ms later */
    TEST_ASSERT_TRUE(scale_pace_due(&w, 0x80u, 0, true, 0));          /* 144 ms later */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_live_roundtrip_and_golden_bytes);
    RUN_TEST(test_state_and_summary_roundtrip);
    RUN_TEST(test_command_parse_validates_everything);
    RUN_TEST(test_decent_weight_vectors);
    RUN_TEST(test_decent_weight_rounding_negative_and_saturation);
    RUN_TEST(test_decent_commands);
    RUN_TEST(test_pace_active_idle_and_change);
    return UNITY_END();
}
