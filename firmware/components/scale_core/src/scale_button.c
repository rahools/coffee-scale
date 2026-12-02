#include "scale_button.h"

void scale_button_init(scale_button_t *b, uint32_t debounce_ms, uint32_t long_ms)
{
    b->debounce_ms = debounce_ms;
    b->long_ms = long_ms;
    b->raw = b->stable = b->long_fired = false;
    b->raw_since_ms = b->pressed_since_ms = 0;
}

scale_btn_event_t scale_button_update(scale_button_t *b, uint32_t now_ms, bool pressed)
{
    if (pressed != b->raw) {
        b->raw = pressed;
        b->raw_since_ms = now_ms;
    }
    if (b->raw != b->stable && (uint32_t)(now_ms - b->raw_since_ms) >= b->debounce_ms) {
        b->stable = b->raw;
        if (b->stable) {
            b->pressed_since_ms = b->raw_since_ms;
            b->long_fired = false;
        } else {
            return b->long_fired ? SCALE_BTN_NONE : SCALE_BTN_SHORT;
        }
    }
    if (b->stable && !b->long_fired && (uint32_t)(now_ms - b->pressed_since_ms) >= b->long_ms) {
        b->long_fired = true;
        return SCALE_BTN_LONG;
    }
    return SCALE_BTN_NONE;
}
