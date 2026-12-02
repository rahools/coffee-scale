#pragma once
/* XIAO ESP32-C6 pin map (decision D6). GPIO numbers are from background knowledge of the XIAO C6
 * pinout: verify against Seeed's pinout diagram when wiring (M1). Avoid GPIO9 (boot strap). */
#define PIN_BATT_ADC   0    /* D0: battery divider (ADC1 ch0, LP pin) */
#define PIN_BTN_A      1    /* D1: Tare/Go, deep-sleep wake (LP pin) */
#define PIN_HX711_SCK  2    /* D2: LP pin so it can be held high in deep sleep */
#define PIN_HX711_DOUT 21   /* D3 */
#define PIN_I2C_SDA    22   /* D4 */
#define PIN_I2C_SCL    23   /* D5 */
#define PIN_BTN_B      19   /* D8 */
