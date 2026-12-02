/* M1 bench firmware: stream raw HX711 counts over the USB console as CSV, and run the signal chain
 * so the result can be checked on the device. Capture with tools/capture.py.
 *
 * Line format (only lines starting "D," are data; everything else is a log line):
 *   D,<seq>,<ts_us>,<raw>
 */
#include <stdio.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "board_pins.h"
#include "hx711.h"
#include "scale_units.h"
#include "scale_chain.h"

static const char *TAG = "scale";
static scale_chain_t s_chain;

static void sample_task(void *arg)
{
    (void)arg;
    uint32_t seq = 0, timeouts = 0;
    scale_chain_cfg_t cfg;
    scale_chain_default_cfg(&cfg);
    scale_chain_init(&s_chain, &cfg);

    for (;;) {
        int32_t raw; int64_t ts;
        esp_err_t e = hx711_read(&raw, &ts, pdMS_TO_TICKS(500));
        if (e == ESP_ERR_TIMEOUT) {
            if ((++timeouts % 4) == 1) ESP_LOGW(TAG, "no data from HX711 (wiring? power? SCK/DOUT pins)");
            continue;
        }
        if (e != ESP_OK) continue;
        printf("D,%lu,%lld,%ld\n", (unsigned long)seq++, (long long)ts, (long)raw);
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "coffee-scale M1 stream firmware, idf %s", esp_get_idf_version());
    hx711_cfg_t hx = { .sck = PIN_HX711_SCK, .dout = PIN_HX711_DOUT };
    ESP_ERROR_CHECK(hx711_init(&hx));
    xTaskCreate(sample_task, "sample", 4096, NULL, 10, NULL);
}
