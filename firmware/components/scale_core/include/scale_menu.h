#pragma once
/* Settings menu for two buttons: B short = next item, A short = change value / run action, B long = exit. */
#include <stdint.h>
#include <stdbool.h>
#include "scale_button.h"

typedef struct {
    bool    auto_start;       /* auto-start/stop of the brew timer */
    uint8_t auto_off_idx;     /* index into scale_menu_auto_off_min[] */
    uint8_t brightness;       /* 0..2 */
    uint8_t units;            /* 0 = g, 1 = oz */
} scale_settings_t;

typedef enum {
    SCALE_MENU_AUTO_START = 0, SCALE_MENU_AUTO_OFF, SCALE_MENU_BRIGHTNESS, SCALE_MENU_UNITS,
    SCALE_MENU_CALIBRATE, SCALE_MENU_EXIT, SCALE_MENU_COUNT
} scale_menu_item_t;

typedef enum { SCALE_MENU_NONE = 0, SCALE_MENU_CHANGED, SCALE_MENU_DO_CALIBRATE, SCALE_MENU_CLOSE } scale_menu_action_t;

typedef struct { scale_menu_item_t item; } scale_menu_t;

extern const uint8_t scale_menu_auto_off_min[4];   /* 1, 2, 5, 10 */

void scale_settings_default(scale_settings_t *s);
void scale_menu_open(scale_menu_t *m);
/* btn: 0 = A, 1 = B. */
scale_menu_action_t scale_menu_event(scale_menu_t *m, scale_settings_t *s, int btn, scale_btn_event_t ev);
const char *scale_menu_item_name(scale_menu_item_t item);
void scale_menu_item_value(const scale_settings_t *s, scale_menu_item_t item, char *buf, int n);
