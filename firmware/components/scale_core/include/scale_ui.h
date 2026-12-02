#pragma once
/* Screens. The UI is a pure function of a model: render(model) -> framebuffer. */
#include "scale_gfx.h"
#include "scale_brew.h"
#include "scale_menu.h"
#include "scale_calib.h"

typedef struct {
    scale_mode_t mode;
    scale_brew_state_t state;
    int32_t  shown_cg;        /* display value, 0.1 g steps */
    int32_t  flow_cg_s;
    uint32_t elapsed_ms;
    int32_t  dose_cg;
    int      battery_pct;
    bool     battery_low;
    bool     ble_connected;
    bool     auto_start;
    bool     stable;
    uint8_t  units;           /* 0 g, 1 oz */
    /* menu */
    bool     in_menu;
    scale_menu_item_t menu_item;
    char     menu_value[16];
    /* calibration flow (drawn when != SCALE_CAL_IDLE) */
    scale_calib_state_t cal_state;
    int32_t  cal_mass_g;
    int      cal_progress_pct;
    /* low-battery shutdown banner */
    bool     shutting_down;
    bool     uncalibrated;    /* no saved calibration: shows UNCALIBRATED in the status row */
} scale_ui_model_t;

void scale_ui_render(scale_fb_t *fb, const scale_ui_model_t *m);

/* Formatting helpers (also tested on their own). */
void scale_ui_fmt_weight(int32_t cg, uint8_t units, char *buf, int n);   /* "-12.3", "1234.5", oz: "0.50" */
void scale_ui_fmt_time(uint32_t ms, char *buf, int n);                   /* "0:05", "12:30" */
void scale_ui_fmt_flow(int32_t cg_s, char *buf, int n);                  /* "3.2" (the unit G/S is drawn separately), never negative */
void scale_ui_fmt_ratio(int32_t ratio_x100, char *buf, int n);           /* "1:2.0" */
