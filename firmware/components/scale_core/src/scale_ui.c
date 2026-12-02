#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scale_ui.h"

static int32_t round_div(int32_t a, int32_t b) { return (a >= 0 ? a + b / 2 : a - b / 2) / b; }

void scale_ui_fmt_weight(int32_t cg, uint8_t units, char *buf, int n)
{
    if (units == 1) {
        int32_t oz100 = round_div((int32_t)((int64_t)cg * 1000 / 1), 28350);   /* oz x 100 */
        snprintf(buf, (size_t)n, "%s%ld.%02ld", oz100 < 0 ? "-" : "", labs((long)oz100) / 100, labs((long)oz100) % 100);
        return;
    }
    int32_t t = round_div(cg, 10);   /* tenths of a gram */
    snprintf(buf, (size_t)n, "%s%ld.%ld", t < 0 ? "-" : "", labs((long)t) / 10, labs((long)t) % 10);
}

void scale_ui_fmt_time(uint32_t ms, char *buf, int n)
{
    uint32_t s = ms / 1000;
    snprintf(buf, (size_t)n, "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
}

void scale_ui_fmt_flow(int32_t cg_s, char *buf, int n)
{
    if (cg_s < 0) cg_s = 0;
    int32_t t = round_div(cg_s, 10);
    snprintf(buf, (size_t)n, "%ld.%ld", (long)(t / 10), (long)(t % 10));
}

void scale_ui_fmt_ratio(int32_t r, char *buf, int n)
{
    int32_t t = round_div(r, 10);
    snprintf(buf, (size_t)n, "1:%ld.%ld", (long)(t / 10), (long)(t % 10));
}

static const char *mode_name(const scale_ui_model_t *m)
{
    if (m->uncalibrated) return "UNCALIBRATED";
    if (m->state == SCALE_BREW_STOPPED) return "DONE";
    switch (m->mode) {
    case SCALE_MODE_WEIGH: return "WEIGH";
    case SCALE_MODE_POUR_OVER: return "POUR-OVER";
    case SCALE_MODE_ESPRESSO: return "ESPRESSO";
    default: return "";
    }
}

static void draw_battery(scale_fb_t *fb, int x, int y, int pct, bool low)
{
    scale_fb_rect(fb, x, y, 14, 7, false);
    scale_fb_rect(fb, x + 14, y + 2, 2, 3, true);              /* terminal */
    int fill = (pct * 10 + 50) / 100;                           /* 0..10 px */
    if (fill > 0) scale_fb_rect(fb, x + 2, y + 2, fill, 3, true);
    if (low) scale_fb_text(fb, x - 8, y, 1, "!");
}

static void draw_ble(scale_fb_t *fb, int x, int y)
{
    /* simple rune-like glyph: vertical line with two arrows */
    for (int j = 0; j < 7; j++) scale_fb_pixel(fb, x + 2, y + j, true);
    scale_fb_pixel(fb, x + 3, y + 1, true); scale_fb_pixel(fb, x + 4, y + 2, true);
    scale_fb_pixel(fb, x + 3, y + 3, true);
    scale_fb_pixel(fb, x + 3, y + 4, true); scale_fb_pixel(fb, x + 4, y + 5, true);
    scale_fb_pixel(fb, x + 3, y + 6, false);
    scale_fb_pixel(fb, x + 0, y + 2, true); scale_fb_pixel(fb, x + 1, y + 3, true);
    scale_fb_pixel(fb, x + 1, y + 4, true); scale_fb_pixel(fb, x + 0, y + 5, true);
}

static void status_row(scale_fb_t *fb, const scale_ui_model_t *m)
{
    scale_fb_text(fb, 0, 0, 1, mode_name(m));
    int x = GFX_W - 16;
    draw_battery(fb, x, 0, m->battery_pct, m->battery_low);
    x -= 14;
    if (m->ble_connected) { draw_ble(fb, x, 0); x -= 8; }
    if (m->auto_start && m->mode != SCALE_MODE_WEIGH) scale_fb_text(fb, x - 6, 0, 1, "A");
}

static void draw_calib(scale_fb_t *fb, const scale_ui_model_t *m)
{
    scale_fb_text(fb, 0, 0, 1, "CALIBRATE");
    scale_fb_rect(fb, 0, 9, GFX_W, 1, true);
    char mass[16];
    switch (m->cal_state) {
    case SCALE_CAL_EMPTY:
        scale_fb_text(fb, 0, 16, 2, "CLEAR THE");
        scale_fb_text(fb, 0, 34, 2, "SCALE");
        scale_fb_text(fb, 0, 57, 1, "B:OK  HOLD B:CANCEL");
        break;
    case SCALE_CAL_CAPTURE_ZERO:
    case SCALE_CAL_CAPTURE_MASS:
        scale_fb_text(fb, 0, 16, 2, "HOLD STILL");
        scale_fb_rect(fb, 0, 40, GFX_W, 10, false);
        scale_fb_rect(fb, 2, 42, (GFX_W - 4) * m->cal_progress_pct / 100, 6, true);
        break;
    case SCALE_CAL_SELECT_MASS:
        snprintf(mass, sizeof mass, "%ld G", (long)m->cal_mass_g);
        scale_fb_text(fb, 0, 14, 2, "PLACE");
        scale_fb_text(fb, 0, 32, 3, mass);
        scale_fb_text(fb, 0, 57, 1, "A:MASS  B:OK");
        break;
    case SCALE_CAL_DONE:
        scale_fb_text(fb, 0, 24, 3, "SAVED");
        break;
    case SCALE_CAL_FAILED:
        scale_fb_text(fb, 0, 18, 3, "FAILED");
        scale_fb_text(fb, 0, 44, 1, "CHECK MASS AND WIRING");
        break;
    default: break;
    }
}

static void draw_menu(scale_fb_t *fb, const scale_ui_model_t *m)
{
    scale_fb_text(fb, 0, 0, 1, "SETTINGS");
    scale_fb_rect(fb, 0, 9, GFX_W, 1, true);
    scale_fb_text(fb, 0, 18, 2, scale_menu_item_name(m->menu_item));
    scale_fb_text(fb, 0, 38, 2, m->menu_value);
    scale_fb_text(fb, 0, 48, 1, "B:NEXT  A:CHANGE");
    scale_fb_text(fb, 0, 57, 1, "HOLD B:EXIT");
}

void scale_ui_render(scale_fb_t *fb, const scale_ui_model_t *m)
{
    scale_fb_clear(fb);
    if (m->shutting_down) {
        scale_fb_text(fb, 14, 18, 2, "BATTERY");
        scale_fb_text(fb, 26, 38, 2, "EMPTY");
        return;
    }
    if (m->cal_state != SCALE_CAL_IDLE) { draw_calib(fb, m); return; }
    if (m->in_menu) { draw_menu(fb, m); return; }

    status_row(fb, m);
    char w[16], t[16], f[16], r[16];
    scale_ui_fmt_weight(m->shown_cg, m->units, w, sizeof w);
    int wx = (GFX_W - scale_fb_text_width(w, 3)) / 2;

    scale_fb_text(fb, wx, m->mode == SCALE_MODE_WEIGH ? 16 : 12, 3, w);
    if (m->mode == SCALE_MODE_WEIGH) {
        const char *u = m->units ? "OZ" : "G";
        scale_fb_text(fb, (GFX_W - scale_fb_text_width(u, 2)) / 2, 44, 2, u);
        return;
    }

    scale_ui_fmt_time(m->elapsed_ms, t, sizeof t);
    scale_fb_text(fb, 0, 38, 2, t);
    if (m->mode == SCALE_MODE_POUR_OVER) {
        scale_ui_fmt_flow(m->flow_cg_s, f, sizeof f);
        int fx = GFX_W - 17 - 2 - scale_fb_text_width(f, 2);      /* value at 2x, unit "G/S" at 1x */
        scale_fb_text(fb, fx, 38, 2, f);
        scale_fb_text(fb, GFX_W - 17, 45, 1, "G/S");
    } else {
        /* espresso: live ratio when a dose is known, otherwise the flow */
        if (m->dose_cg > 0 && m->shown_cg > 0) {
            scale_ui_fmt_ratio((int32_t)((int64_t)m->shown_cg * 100 / m->dose_cg), r, sizeof r);
            scale_fb_text(fb, GFX_W - scale_fb_text_width(r, 2), 38, 2, r);
        } else {
            scale_ui_fmt_flow(m->flow_cg_s, r, sizeof r);
            scale_fb_text(fb, GFX_W - 17 - 2 - scale_fb_text_width(r, 2), 38, 2, r);
            scale_fb_text(fb, GFX_W - 17, 45, 1, "G/S");
        }
    }
    /* hint row: what button A does now */
    const char *hint = "";
    switch (m->state) {
    case SCALE_BREW_IDLE:    hint = (m->mode == SCALE_MODE_ESPRESSO) ? "A:DOSE+TARE" : "A:TARE"; break;
    case SCALE_BREW_ARMED:   hint = m->auto_start ? "POUR TO START" : "A:START"; break;
    case SCALE_BREW_RUNNING: hint = "A:STOP"; break;
    case SCALE_BREW_STOPPED: hint = "A:RESUME HOLD A:RESET"; break;
    }
    scale_fb_text(fb, 0, 57, 1, hint);
    if (m->dose_cg > 0 && m->mode == SCALE_MODE_ESPRESSO) {
        char d[16]; scale_ui_fmt_weight(m->dose_cg, 0, d, sizeof d);
        char line[24]; snprintf(line, sizeof line, "DOSE %sG", d);
        scale_fb_text(fb, 0, 28, 1, line);
    }
}
