#pragma once
/* SSD1306 128x64 over I2C (IDF i2c_master). The framebuffer from scale_gfx is already in page format. */
#include "esp_err.h"
#include "scale_gfx.h"

esp_err_t ssd1306_init(int sda, int scl, uint8_t addr7, uint32_t hz);
esp_err_t ssd1306_flush(const scale_fb_t *fb);
esp_err_t ssd1306_set_contrast(uint8_t level);
esp_err_t ssd1306_power(bool on);   /* display off keeps RAM and drops current to a few uA */
