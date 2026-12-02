#include "board_io.h"
#include "board_pins.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "scale_battery.h"

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;
static adc_channel_t s_chan;
static bool s_have_cali;

esp_err_t board_io_init(void)
{
    gpio_config_t in = {
        .pin_bit_mask = (1ULL << PIN_BTN_A) | (1ULL << PIN_BTN_B),
        .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    esp_err_t e = gpio_config(&in);
    if (e != ESP_OK) return e;

    adc_unit_t unit;
    e = adc_oneshot_io_to_channel(PIN_BATT_ADC, &unit, &s_chan);
    if (e != ESP_OK) return e;
    adc_oneshot_unit_init_cfg_t uc = { .unit_id = unit };
    e = adc_oneshot_new_unit(&uc, &s_adc);
    if (e != ESP_OK) return e;
    adc_oneshot_chan_cfg_t cc = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT };
    e = adc_oneshot_config_channel(s_adc, s_chan, &cc);
    if (e != ESP_OK) return e;

    adc_cali_curve_fitting_config_t cf = { .unit_id = unit, .chan = s_chan, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT };
    s_have_cali = (adc_cali_create_scheme_curve_fitting(&cf, &s_cali) == ESP_OK);
    return ESP_OK;
}

bool board_btn_a_pressed(void) { return gpio_get_level(PIN_BTN_A) == 0; }
bool board_btn_b_pressed(void) { return gpio_get_level(PIN_BTN_B) == 0; }

int32_t board_battery_mv(void)
{
    int raw = 0, mv = 0;
    int64_t sum = 0;
    for (int i = 0; i < 8; i++) {
        if (adc_oneshot_read(s_adc, s_chan, &raw) != ESP_OK) return -1;
        sum += raw;
    }
    raw = (int)(sum / 8);
    if (s_have_cali) {
        if (adc_cali_raw_to_voltage(s_cali, raw, &mv) != ESP_OK) return -1;
    } else {
        mv = raw * 1100 / 4095 * 3;   /* rough: 12 dB attenuation spans ~0..3.1 V */
    }
    return scale_batt_mv_from_pin(mv, 2, 1);   /* two equal resistors */
}
