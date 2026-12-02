#pragma once
/* Buttons (active low, internal pull-up) and the battery divider on A0. */
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

esp_err_t board_io_init(void);
bool board_btn_a_pressed(void);
bool board_btn_b_pressed(void);
/* Cell voltage in mV, from ADC with calibration and the 1:2 divider. Negative on error. */
int32_t board_battery_mv(void);
