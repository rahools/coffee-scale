#pragma once
/* Debounced button with short/long press events. Feed it the raw pin state each tick (e.g. every 5 ms).
 * SHORT fires on release; LONG fires while still held, once the hold time is reached (no SHORT after it). */
#include <stdint.h>
#include <stdbool.h>

typedef enum { SCALE_BTN_NONE = 0, SCALE_BTN_SHORT, SCALE_BTN_LONG } scale_btn_event_t;

typedef struct {
    uint32_t debounce_ms, long_ms;
    bool raw, stable, long_fired;
    uint32_t raw_since_ms, pressed_since_ms;
} scale_button_t;

void scale_button_init(scale_button_t *b, uint32_t debounce_ms, uint32_t long_ms);
scale_btn_event_t scale_button_update(scale_button_t *b, uint32_t now_ms, bool pressed);
