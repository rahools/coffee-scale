#include "hx711.h"
#include "scale_units.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "esp_attr.h"
#include "freertos/task.h"

static hx711_cfg_t s_cfg;
static TaskHandle_t s_waiter;
static volatile int64_t s_edge_us;
static bool s_inited;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

static void IRAM_ATTR dout_isr(void *arg)
{
    (void)arg;
    s_edge_us = esp_timer_get_time();
    BaseType_t woken = pdFALSE;
    if (s_waiter) {
        vTaskNotifyGiveFromISR(s_waiter, &woken);
    }
    if (woken) portYIELD_FROM_ISR();
}

esp_err_t hx711_init(const hx711_cfg_t *cfg)
{
    if (s_inited) return ESP_ERR_INVALID_STATE;
    s_cfg = *cfg;

    gpio_config_t out = {
        .pin_bit_mask = 1ULL << cfg->sck,
        .mode = GPIO_MODE_OUTPUT,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&out));
    gpio_set_level(cfg->sck, 0);   /* SCK low = powered up */

    gpio_config_t in = {
        .pin_bit_mask = 1ULL << cfg->dout,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,   /* defined level if the module is unplugged */
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&in));

    esp_err_t e = gpio_install_isr_service(0);
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return e;   /* INVALID_STATE: already installed */
    ESP_ERROR_CHECK(gpio_isr_handler_add(cfg->dout, dout_isr, NULL));
    s_inited = true;
    return ESP_OK;
}

/* 25 pulses, interrupts off. DOUT must already be low (data ready). */
static int32_t IRAM_ATTR read_24bit_locked(void)
{
    uint32_t v = 0;
    portENTER_CRITICAL(&s_mux);
    for (int i = 0; i < 24; i++) {
        gpio_set_level(s_cfg.sck, 1);
        esp_rom_delay_us(1);
        v = (v << 1) | (uint32_t)gpio_get_level(s_cfg.dout);
        gpio_set_level(s_cfg.sck, 0);
        esp_rom_delay_us(1);
    }
    /* 25th pulse selects channel A, gain 128 for the next conversion */
    gpio_set_level(s_cfg.sck, 1);
    esp_rom_delay_us(1);
    gpio_set_level(s_cfg.sck, 0);
    portEXIT_CRITICAL(&s_mux);
    return scale_sign_extend_24(v);
}

esp_err_t hx711_read(int32_t *raw, int64_t *ts_us, TickType_t timeout)
{
    if (!s_inited || !raw) return ESP_ERR_INVALID_STATE;
    s_waiter = xTaskGetCurrentTaskHandle();

    /* If DOUT is already low a conversion is waiting and its edge may have been missed. */
    if (gpio_get_level(s_cfg.dout) == 0) {
        s_edge_us = esp_timer_get_time();
        ulTaskNotifyTake(pdTRUE, 0);   /* clear any stale notification */
    } else if (ulTaskNotifyTake(pdTRUE, timeout) == 0) {
        return ESP_ERR_TIMEOUT;
    }
    int64_t t = s_edge_us;
    if (gpio_get_level(s_cfg.dout) != 0) {
        return ESP_ERR_INVALID_RESPONSE;   /* edge was a glitch: DOUT went high again */
    }
    /* The data bits toggle DOUT; keep those edges from raising the data-ready interrupt. */
    gpio_intr_disable(s_cfg.dout);
    *raw = read_24bit_locked();
    gpio_intr_enable(s_cfg.dout);
    if (ts_us) *ts_us = t;
    return ESP_OK;
}

esp_err_t hx711_power_down(void)
{
    if (!s_inited) return ESP_ERR_INVALID_STATE;
    gpio_set_level(s_cfg.sck, 1);   /* held high > 60 us */
    return ESP_OK;
}

esp_err_t hx711_power_up(void)
{
    if (!s_inited) return ESP_ERR_INVALID_STATE;
    gpio_set_level(s_cfg.sck, 0);
    return ESP_OK;
}
