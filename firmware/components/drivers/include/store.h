#pragma once
/* NVS persistence for calibration and settings. */
#include <stdbool.h>
#include "esp_err.h"
#include "scale_units.h"
#include "scale_menu.h"

esp_err_t store_init(void);
bool store_load_cal(scale_cal_t *cal);              /* false if none saved */
esp_err_t store_save_cal(const scale_cal_t *cal);
void store_load_settings(scale_settings_t *s);      /* defaults if none saved */
esp_err_t store_save_settings(const scale_settings_t *s);
