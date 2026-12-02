#include <stdio.h>
#include "scale_menu.h"

const uint8_t scale_menu_auto_off_min[4] = {1, 2, 5, 10};

void scale_settings_default(scale_settings_t *s)
{
    s->auto_start = true;
    s->auto_off_idx = 2;    /* 5 min */
    s->brightness = 1;
    s->units = 0;
}

void scale_menu_open(scale_menu_t *m) { m->item = SCALE_MENU_AUTO_START; }

scale_menu_action_t scale_menu_event(scale_menu_t *m, scale_settings_t *s, int btn, scale_btn_event_t ev)
{
    if (ev == SCALE_BTN_NONE) return SCALE_MENU_NONE;
    if (btn == 1 && ev == SCALE_BTN_LONG) return SCALE_MENU_CLOSE;
    if (btn == 1 && ev == SCALE_BTN_SHORT) {
        m->item = (scale_menu_item_t)((m->item + 1) % SCALE_MENU_COUNT);
        return SCALE_MENU_NONE;
    }
    if (btn == 0 && ev == SCALE_BTN_SHORT) {
        switch (m->item) {
        case SCALE_MENU_AUTO_START: s->auto_start = !s->auto_start; return SCALE_MENU_CHANGED;
        case SCALE_MENU_AUTO_OFF:   s->auto_off_idx = (uint8_t)((s->auto_off_idx + 1) % 4); return SCALE_MENU_CHANGED;
        case SCALE_MENU_BRIGHTNESS: s->brightness = (uint8_t)((s->brightness + 1) % 3); return SCALE_MENU_CHANGED;
        case SCALE_MENU_UNITS:      s->units = (uint8_t)((s->units + 1) % 2); return SCALE_MENU_CHANGED;
        case SCALE_MENU_CALIBRATE:  return SCALE_MENU_DO_CALIBRATE;
        case SCALE_MENU_EXIT:       return SCALE_MENU_CLOSE;
        default: break;
        }
    }
    return SCALE_MENU_NONE;
}

const char *scale_menu_item_name(scale_menu_item_t item)
{
    switch (item) {
    case SCALE_MENU_AUTO_START: return "AUTO START";
    case SCALE_MENU_AUTO_OFF:   return "AUTO OFF";
    case SCALE_MENU_BRIGHTNESS: return "BRIGHTNESS";
    case SCALE_MENU_UNITS:      return "UNITS";
    case SCALE_MENU_CALIBRATE:  return "CALIBRATE";
    case SCALE_MENU_EXIT:       return "EXIT";
    default: return "";
    }
}

void scale_menu_item_value(const scale_settings_t *s, scale_menu_item_t item, char *buf, int n)
{
    switch (item) {
    case SCALE_MENU_AUTO_START: snprintf(buf, (size_t)n, "%s", s->auto_start ? "ON" : "OFF"); break;
    case SCALE_MENU_AUTO_OFF:   snprintf(buf, (size_t)n, "%d MIN", scale_menu_auto_off_min[s->auto_off_idx % 4]); break;
    case SCALE_MENU_BRIGHTNESS: snprintf(buf, (size_t)n, "%d", s->brightness + 1); break;
    case SCALE_MENU_UNITS:      snprintf(buf, (size_t)n, "%s", s->units ? "OZ" : "G"); break;
    default: buf[0] = '\0'; break;
    }
}
