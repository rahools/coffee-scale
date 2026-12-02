#include <string.h>
#include "ssd1306.h"
#include "driver/i2c_master.h"

static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_dev;

static esp_err_t cmd(const uint8_t *c, size_t n)
{
    uint8_t buf[8];
    if (n > sizeof buf - 1) return ESP_ERR_INVALID_SIZE;
    buf[0] = 0x00;                         /* control byte: commands */
    memcpy(buf + 1, c, n);
    return i2c_master_transmit(s_dev, buf, n + 1, 100);
}

esp_err_t ssd1306_init(int sda, int scl, uint8_t addr7, uint32_t hz)
{
    i2c_master_bus_config_t bc = {
        .i2c_port = I2C_NUM_0, .sda_io_num = sda, .scl_io_num = scl,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,     /* most modules have their own pull-ups; harmless */
    };
    esp_err_t e = i2c_new_master_bus(&bc, &s_bus);
    if (e != ESP_OK) return e;
    i2c_device_config_t dc = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr7, .scl_speed_hz = hz };
    e = i2c_master_bus_add_device(s_bus, &dc, &s_dev);
    if (e != ESP_OK) return e;

    static const uint8_t init[][2] = {
        {0xAE, 0}, {0xD5, 0x80}, {0xA8, 0x3F}, {0xD3, 0x00}, {0x40, 0}, {0x8D, 0x14},   /* charge pump on */
        {0x20, 0x00},                                                                      /* horizontal addressing */
        {0xA1, 0}, {0xC8, 0}, {0xDA, 0x12}, {0x81, 0x7F}, {0xD9, 0xF1}, {0xDB, 0x40},
        {0xA4, 0}, {0xA6, 0}, {0xAF, 0},
    };
    static const uint8_t single[] = {0x40, 0xA1, 0xC8, 0xA4, 0xA6, 0xAF};   /* commands that take no argument */
    for (size_t i = 0; i < sizeof init / sizeof init[0]; i++) {
        bool one = false;
        for (size_t j = 0; j < sizeof single; j++) if (init[i][0] == single[j]) one = true;
        if (init[i][0] == 0xAE) one = true;
        e = cmd(init[i], one ? 1 : 2);
        if (e != ESP_OK) return e;
    }
    return ESP_OK;
}

esp_err_t ssd1306_flush(const scale_fb_t *fb)
{
    static const uint8_t window[] = {0x21, 0, 127, 0x22, 0, 7};   /* columns 0..127, pages 0..7 */
    esp_err_t e = cmd(window, sizeof window);
    if (e != ESP_OK) return e;
    uint8_t line[1 + GFX_W];
    line[0] = 0x40;                                               /* control byte: data */
    for (int page = 0; page < GFX_H / 8; page++) {
        memcpy(line + 1, &fb->buf[page * GFX_W], GFX_W);
        e = i2c_master_transmit(s_dev, line, sizeof line, 100);
        if (e != ESP_OK) return e;
    }
    return ESP_OK;
}

esp_err_t ssd1306_set_contrast(uint8_t level)
{
    uint8_t c[2] = {0x81, level};
    return cmd(c, 2);
}

esp_err_t ssd1306_power(bool on)
{
    uint8_t c = on ? 0xAF : 0xAE;
    return cmd(&c, 1);
}
