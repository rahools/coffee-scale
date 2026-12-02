#include <unity.h>
#include <string.h>
#include <stdio.h>
#include "scale_ui.h"

void setUp(void) {}
void tearDown(void) {}

static int lit(const scale_fb_t *fb, int x0, int y0, int x1, int y1)
{
    int n = 0;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += scale_fb_get(fb, x, y);
    return n;
}

void test_format_weight(void)
{
    char b[16];
    scale_ui_fmt_weight(24680, 0, b, sizeof b); TEST_ASSERT_EQUAL_STRING("246.8", b);
    scale_ui_fmt_weight(0, 0, b, sizeof b);     TEST_ASSERT_EQUAL_STRING("0.0", b);
    scale_ui_fmt_weight(-1234, 0, b, sizeof b); TEST_ASSERT_EQUAL_STRING("-12.3", b);
    scale_ui_fmt_weight(-4, 0, b, sizeof b);    TEST_ASSERT_EQUAL_STRING("0.0", b);       /* never "-0.0" */
    scale_ui_fmt_weight(500000, 0, b, sizeof b); TEST_ASSERT_EQUAL_STRING("5000.0", b);
    scale_ui_fmt_weight(2835, 1, b, sizeof b);  TEST_ASSERT_EQUAL_STRING("1.00", b);       /* 28.35 g = 1 oz */
}

void test_format_time_flow_ratio(void)
{
    char b[16];
    scale_ui_fmt_time(5999, b, sizeof b);   TEST_ASSERT_EQUAL_STRING("0:05", b);
    scale_ui_fmt_time(750000, b, sizeof b); TEST_ASSERT_EQUAL_STRING("12:30", b);
    scale_ui_fmt_flow(330, b, sizeof b);    TEST_ASSERT_EQUAL_STRING("3.3", b);
    scale_ui_fmt_flow(-50, b, sizeof b);    TEST_ASSERT_EQUAL_STRING("0.0", b);
    scale_ui_fmt_ratio(200, b, sizeof b);   TEST_ASSERT_EQUAL_STRING("1:2.0", b);
}

void test_text_width_and_glyph_coverage(void)
{
    TEST_ASSERT_EQUAL_INT(0, scale_fb_text_width("", 2));
    TEST_ASSERT_EQUAL_INT(5, scale_fb_text_width("A", 1));
    TEST_ASSERT_EQUAL_INT(11, scale_fb_text_width("AB", 1));
    /* every character the UI strings can contain must draw something */
    const char *all = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-:/%+=<>^~";
    for (const char *c = all; *c; c++) {
        scale_fb_t fb; scale_fb_clear(&fb);
        char s[2] = {*c, 0};
        scale_fb_text(&fb, 0, 0, 1, s);
        char m[32]; snprintf(m, sizeof m, "glyph '%c' is missing", *c);
        TEST_ASSERT_TRUE_MESSAGE(lit(&fb, 0, 0, 8, 8) > 0, m);
    }
}

void test_worst_case_layouts_fit(void)
{
    TEST_ASSERT_TRUE(scale_fb_text_width("-5000.0", 3) <= GFX_W);
    TEST_ASSERT_TRUE(scale_fb_text_width("5000.0", 3) <= GFX_W);
    /* bottom row: time on the left, flow value + unit on the right must not overlap */
    int time_w = scale_fb_text_width("99:59", 2);
    int flow_x = GFX_W - 17 - 2 - scale_fb_text_width("99.9", 2);
    TEST_ASSERT_TRUE_MESSAGE(time_w < flow_x, "time and flow overlap in the worst case");
    /* longest menu strings */
    TEST_ASSERT_TRUE(scale_fb_text_width("BRIGHTNESS", 2) <= GFX_W);
    const char *hints[] = {"B:NEXT  A:CHANGE", "HOLD B:EXIT", "A:RESUME HOLD A:RESET", "A:DOSE+TARE", "A:TARE", "POUR TO START", "A:START", "A:STOP", "DOSE 18.0G"};
    for (unsigned i = 0; i < sizeof hints / sizeof hints[0]; i++) {
        char msg[48]; snprintf(msg, sizeof msg, "hint too wide: %s", hints[i]);
        TEST_ASSERT_TRUE_MESSAGE(scale_fb_text_width(hints[i], 1) <= GFX_W, msg);
    }
}

void test_render_screens_are_not_blank_and_stay_in_bounds(void)
{
    scale_ui_model_t m; memset(&m, 0, sizeof m);
    m.battery_pct = 50; m.ble_connected = true; m.auto_start = true;
    for (int mode = 0; mode < SCALE_MODE_COUNT; mode++) {
        for (int st = 0; st < 4; st++) {
            m.mode = (scale_mode_t)mode; m.state = (scale_brew_state_t)st;
            m.shown_cg = 12345; m.elapsed_ms = 65000; m.flow_cg_s = 300; m.dose_cg = 1800;
            scale_fb_t fb; scale_ui_render(&fb, &m);
            TEST_ASSERT_TRUE(lit(&fb, 0, 0, GFX_W, GFX_H) > 100);
            TEST_ASSERT_TRUE_MESSAGE(lit(&fb, 0, 0, GFX_W, 8) > 20, "status row must show something");
        }
    }
    m.in_menu = true; m.menu_item = SCALE_MENU_BRIGHTNESS; strcpy(m.menu_value, "2");
    scale_fb_t fb; scale_ui_render(&fb, &m);
    TEST_ASSERT_TRUE(lit(&fb, 0, 18, GFX_W, 34) > 50);
    m.in_menu = false; m.shutting_down = true;
    scale_ui_render(&fb, &m);
    TEST_ASSERT_TRUE(lit(&fb, 0, 18, GFX_W, 56) > 50);
}

void test_pixel_page_layout_matches_ssd1306(void)
{
    scale_fb_t fb; scale_fb_clear(&fb);
    scale_fb_pixel(&fb, 5, 0, true);    /* page 0, bit 0 */
    scale_fb_pixel(&fb, 5, 9, true);    /* page 1, bit 1 */
    scale_fb_pixel(&fb, 127, 63, true); /* last page, bit 7 */
    TEST_ASSERT_EQUAL_HEX8(0x01, fb.buf[0 * 128 + 5]);
    TEST_ASSERT_EQUAL_HEX8(0x02, fb.buf[1 * 128 + 5]);
    TEST_ASSERT_EQUAL_HEX8(0x80, fb.buf[7 * 128 + 127]);
    scale_fb_pixel(&fb, -1, 0, true); scale_fb_pixel(&fb, 128, 0, true); scale_fb_pixel(&fb, 0, 64, true);   /* clipped, no crash */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_format_weight);
    RUN_TEST(test_format_time_flow_ratio);
    RUN_TEST(test_text_width_and_glyph_coverage);
    RUN_TEST(test_worst_case_layouts_fit);
    RUN_TEST(test_render_screens_are_not_blank_and_stay_in_bounds);
    RUN_TEST(test_pixel_page_layout_matches_ssd1306);
    return UNITY_END();
}
