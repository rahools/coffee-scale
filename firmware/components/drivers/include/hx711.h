#pragma once
/* HX711 driver, channel A gain 128 (25 clock pulses per conversion).
 *
 * The falling edge of DOUT (data ready) timestamps the sample in an ISR and wakes the reading task,
 * so the sample time does not depend on task scheduling. The 25-pulse read runs with interrupts
 * disabled (about 50 us): SCK high for more than 60 us would power the chip down.
 * Single instance, single reader task. */
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "driver/gpio.h"

#define HX711_RAW_MAX   8388607     /* 0x7FFFFF */
#define HX711_RAW_MIN  (-8388608)   /* 0x800000 */

typedef struct {
    gpio_num_t sck;
    gpio_num_t dout;
} hx711_cfg_t;

esp_err_t hx711_init(const hx711_cfg_t *cfg);

/* Block until a conversion is ready, then read it. raw is sign-extended 24-bit.
 * ts_us (optional) is esp_timer time of the data-ready edge. ESP_ERR_TIMEOUT if nothing arrived. */
esp_err_t hx711_read(int32_t *raw, int64_t *ts_us, TickType_t timeout);

/* True if the reading is at either rail (cell overloaded, miswired or disconnected). */
static inline bool hx711_is_saturated(int32_t raw) { return raw >= HX711_RAW_MAX || raw <= HX711_RAW_MIN; }

/* Power down (SCK high) / up (SCK low). After power up the first conversion takes ~400 ms to settle. */
esp_err_t hx711_power_down(void);
esp_err_t hx711_power_up(void);
