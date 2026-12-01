#include <stdio.h>
#include "esp_log.h"
#include "esp_chip_info.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "scale_units.h"

static const char *TAG = "scale";

void app_main(void)
{
    esp_chip_info_t info;
    esp_chip_info(&info);
    ESP_LOGI(TAG, "coffee-scale S1 hello: chip model=%d cores=%d rev=%d idf=%s",
             info.model, info.cores, info.revision, esp_get_idf_version());
    scale_cal_t cal = { .offset = 0, .counts_per_kg = 100000 };
    ESP_LOGI(TAG, "scale_core check: raw 10000 -> %ld cg (expect 10000)", (long)scale_raw_to_cg(&cal, 10000));
    for (int i = 0;; i++) {
        ESP_LOGI(TAG, "tick %d", i);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
