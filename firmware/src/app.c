/* The scale. Two tasks share one state struct under a mutex:
 *   sample_task: HX711 -> calibration -> signal chain -> brew session (auto start/stop)
 *   ui_task:     buttons, menu, calibration flow, battery, auto-off / deep sleep, OLED
 * Hardware-facing code written before the board was on the bench: expect a bug-fix pass. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_sleep.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "board_pins.h"
#include "board_io.h"
#include "hx711.h"
#include "ssd1306.h"
#include "store.h"
#include "scale_units.h"
#include "scale_chain.h"
#include "scale_brew.h"
#include "scale_menu.h"
#include "scale_calib.h"
#include "scale_battery.h"
#include "scale_ui.h"
#include "scale_remote.h"
#include "ble.h"
#include "app.h"

static const char *TAG = "app";

#define DEFAULT_CPK        430000      /* 5 kg cell, 1 mV/V, 3.3 V, gain 128: estimate, replaced by calibration */
#define BTN_DEBOUNCE_MS    20
#define BTN_LONG_MS        700
#define UI_TICK_MS         5
#define RENDER_EVERY_MS    100
#define BATT_EVERY_MS      5000
#define ACTIVITY_DELTA_CG  50          /* 0.5 g counts as activity */

typedef struct {
    SemaphoreHandle_t lock;
    scale_cal_t cal;
    bool have_cal;
    scale_settings_t set;
    scale_chain_t chain;
    scale_chain_out_t out;
    int32_t raw;
    bool hx_ok;
    scale_brew_t brew;
    scale_menu_t menu;
    bool in_menu;
    scale_calib_t calib;
    scale_batt_t batt;
    uint32_t last_activity_ms;
    int32_t activity_ref_cg;
    bool warmed;
} app_t;

static app_t A;

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static void activity(void) { A.last_activity_ms = now_ms(); }

static void apply_brightness(void)
{
    static const uint8_t level[3] = {0x10, 0x7F, 0xFF};
    ssd1306_set_contrast(level[A.set.brightness % 3]);
}

/* ---------------- sampling ---------------- */
static void sample_task(void *arg)
{
    (void)arg;
    uint32_t n = 0, timeouts = 0;
    for (;;) {
        int32_t raw; int64_t ts;
        esp_err_t e = hx711_read(&raw, &ts, pdMS_TO_TICKS(500));
        if (e == ESP_ERR_TIMEOUT) {
            if ((++timeouts % 4) == 1) ESP_LOGW(TAG, "no data from HX711");
            xSemaphoreTake(A.lock, portMAX_DELAY); A.hx_ok = false; xSemaphoreGive(A.lock);
            continue;
        }
        if (e != ESP_OK) continue;

        uint32_t t = (uint32_t)(ts / 1000);
        xSemaphoreTake(A.lock, portMAX_DELAY);
        A.hx_ok = !hx711_is_saturated(raw);
        A.raw = raw;
        scale_calib_sample(&A.calib, raw);
        int32_t cg = scale_raw_to_cg(&A.cal, raw);
        scale_chain_out_t o = scale_chain_push(&A.chain, t, cg);
        A.out = o;
        if (!A.warmed && ++n == 80) {            /* 1 s after boot: zero on whatever is (not) on the platform */
            scale_chain_tare(&A.chain);
            A.warmed = true;
        }
        if (o.event == SCALE_AUTO_EVENT_START) scale_brew_auto_start(&A.brew, scale_auto_start_ms(&A.chain.autod));
        if (o.event == SCALE_AUTO_EVENT_STOP)  scale_brew_auto_stop(&A.brew, scale_auto_stop_ms(&A.chain.autod));
        scale_brew_push(&A.brew, t, o.net_cg, o.flow_cg_s);
        if (abs(o.gross_cg - A.activity_ref_cg) > ACTIVITY_DELTA_CG) {
            A.activity_ref_cg = o.gross_cg;
            activity();
        }
        xSemaphoreGive(A.lock);
    }
}

/* ---------------- power ---------------- */
static void go_to_sleep(const char *why)
{
    ESP_LOGI(TAG, "deep sleep: %s", why);
    ble_stop();
    vTaskDelay(pdMS_TO_TICKS(150));                  /* let the disconnects go out */
    ssd1306_power(false);
    /* SCK is an LP pin (GPIO2): drive it high and latch it through deep sleep so the HX711 stays powered down
     * (~1 uA instead of ~1.5 mA). */
    hx711_power_down();
    rtc_gpio_init(PIN_HX711_SCK);
    rtc_gpio_set_direction(PIN_HX711_SCK, RTC_GPIO_MODE_OUTPUT_ONLY);
    rtc_gpio_set_level(PIN_HX711_SCK, 1);
    rtc_gpio_hold_en(PIN_HX711_SCK);
    rtc_gpio_pullup_en(PIN_BTN_A);                   /* button A is an LP pin: keep its pull-up through sleep */
    rtc_gpio_pulldown_dis(PIN_BTN_A);
    esp_deep_sleep_enable_gpio_wakeup(1ULL << PIN_BTN_A, ESP_GPIO_WAKEUP_GPIO_LOW);
    esp_deep_sleep_start();
}

/* ---------------- UI ---------------- */
static void fill_model(scale_ui_model_t *m, uint32_t now)
{
    memset(m, 0, sizeof *m);
    m->mode = A.brew.mode;
    m->state = A.brew.state;
    m->shown_cg = A.out.shown_cg;
    m->flow_cg_s = A.out.flow_cg_s;
    m->elapsed_ms = scale_brew_elapsed_ms(&A.brew, now);
    m->dose_cg = A.brew.dose_cg;
    m->battery_pct = scale_batt_percent(A.batt.avg_mv);
    m->battery_low = A.batt.low;
    m->ble_connected = ble_client_count() > 0;
    m->auto_start = A.set.auto_start;
    m->stable = A.out.stable;
    m->units = A.set.units;
    m->in_menu = A.in_menu;
    m->menu_item = A.menu.item;
    scale_menu_item_value(&A.set, A.menu.item, m->menu_value, sizeof m->menu_value);
    m->cal_state = A.calib.state;
    m->cal_mass_g = scale_calib_mass_g(&A.calib);
    m->cal_progress_pct = scale_calib_progress_pct(&A.calib);
    m->uncalibrated = !A.have_cal;
}

static void handle_button(int btn, scale_btn_event_t ev, uint32_t now)
{
    if (ev == SCALE_BTN_NONE) return;
    activity();

    if (A.calib.state != SCALE_CAL_IDLE) {
        scale_calib_state_t before = A.calib.state;
        scale_calib_event(&A.calib, btn, ev);
        if (before == SCALE_CAL_DONE && A.calib.state == SCALE_CAL_IDLE) {
            A.cal = A.calib.result;
            A.have_cal = true;
            store_save_cal(&A.cal);
            scale_chain_tare(&A.chain);
            ESP_LOGI(TAG, "calibration saved: offset=%ld counts/kg=%ld", (long)A.cal.offset, (long)A.cal.counts_per_kg);
        }
        return;
    }
    if (A.in_menu) {
        scale_menu_action_t act = scale_menu_event(&A.menu, &A.set, btn, ev);
        if (act == SCALE_MENU_CHANGED) { store_save_settings(&A.set); apply_brightness(); }
        if (act == SCALE_MENU_DO_CALIBRATE) { A.in_menu = false; scale_calib_start(&A.calib); }
        if (act == SCALE_MENU_CLOSE) A.in_menu = false;
        return;
    }
    if (btn == 0 && ev == SCALE_BTN_SHORT) {
        if (scale_brew_press_a(&A.brew, now, A.out.net_cg) == SCALE_ACT_TARE) {
            scale_chain_tare(&A.chain);
            if (A.brew.mode != SCALE_MODE_WEIGH && A.set.auto_start) scale_chain_auto_arm(&A.chain, true);
        }
    } else if (btn == 0 && ev == SCALE_BTN_LONG) {
        scale_brew_reset(&A.brew);
        scale_chain_auto_arm(&A.chain, false);
    } else if (btn == 1 && ev == SCALE_BTN_SHORT) {
        scale_brew_next_mode(&A.brew);
        scale_chain_auto_arm(&A.chain, false);
    } else if (btn == 1 && ev == SCALE_BTN_LONG) {
        scale_menu_open(&A.menu);
        A.in_menu = true;
    }
}

static void ui_task(void *arg)
{
    (void)arg;
    scale_button_t ba, bb;
    scale_button_init(&ba, BTN_DEBOUNCE_MS, BTN_LONG_MS);
    scale_button_init(&bb, BTN_DEBOUNCE_MS, BTN_LONG_MS);
    static scale_fb_t fb;
    uint32_t next_render = 0, next_batt = 0;
    scale_brew_state_t prev_brew = SCALE_BREW_IDLE;

    for (;;) {
        uint32_t now = now_ms();
        scale_btn_event_t ea = scale_button_update(&ba, now, board_btn_a_pressed());
        scale_btn_event_t eb = scale_button_update(&bb, now, board_btn_b_pressed());

        xSemaphoreTake(A.lock, portMAX_DELAY);
        handle_button(0, ea, now);
        handle_button(1, eb, now);

        scale_cmd_t rc;
        while (ble_poll_cmd(&rc)) {
            if (A.calib.state != SCALE_CAL_IDLE) continue;           /* commands wait their turn: not during calibration */
            activity();
            if (scale_remote_apply(&rc, &A.brew, &A.chain, &A.set, now).settings_changed) store_save_settings(&A.set);
        }
        bool have_summary = false;
        scale_summary_wire_t sw;
        if (prev_brew == SCALE_BREW_RUNNING && A.brew.state == SCALE_BREW_STOPPED) {
            scale_brew_summary_t bs;
            scale_brew_summary(&A.brew, now, &bs);
            scale_summary_to_wire(&bs, A.brew.log_n, &sw);
            have_summary = true;
        }
        prev_brew = A.brew.state;

        if ((int32_t)(now - next_batt) >= 0) {
            next_batt = now + BATT_EVERY_MS;
            int32_t mv = board_battery_mv();
            if (mv > 0) scale_batt_push(&A.batt, mv);
        }

        bool sleep_now = false;
        const char *why = "";
        uint32_t idle_ms = now - A.last_activity_ms;
        bool brewing = A.brew.state == SCALE_BREW_RUNNING;
        if (!brewing && idle_ms > (uint32_t)scale_menu_auto_off_min[A.set.auto_off_idx % 4] * 60000u) { sleep_now = true; why = "idle"; }

        scale_ui_model_t m;
        fill_model(&m, now);
        if (A.batt.critical) { m.shutting_down = true; sleep_now = true; why = "battery critical"; }
        bool render = (int32_t)(now - next_render) >= 0 || m.shutting_down;
        if (render) { next_render = now + RENDER_EVERY_MS; scale_ui_render(&fb, &m); }

        scale_live_t live = {
            .flags = (uint8_t)((A.out.stable ? SCALE_LIVE_F_STABLE : 0) | (A.have_cal ? 0 : SCALE_LIVE_F_UNCAL)),
            .mode = (uint8_t)A.brew.mode, .state = (uint8_t)A.brew.state, .weight_cg = A.out.net_cg,
            .flow_cg_s = (int16_t)(A.out.flow_cg_s > 32767 ? 32767 : A.out.flow_cg_s < -32768 ? -32768 : A.out.flow_cg_s),
            .elapsed_ms = m.elapsed_ms, .battery_pct = m.battery_pct };
        int32_t shown_cg = A.out.shown_cg;
        bool active = A.brew.state == SCALE_BREW_RUNNING || !A.out.stable;
        scale_state_t st = {
            .version = SCALE_PROTO_VERSION, .mode = (uint8_t)A.brew.mode, .state = (uint8_t)A.brew.state, .battery_pct = m.battery_pct,
            .flags = (uint8_t)((A.set.auto_start ? SCALE_STATE_F_AUTO_START : 0) | (A.set.units ? SCALE_STATE_F_UNITS_OZ : 0) |
                               (A.have_cal ? 0 : SCALE_STATE_F_UNCAL) | (A.batt.low ? SCALE_STATE_F_BATT_LOW : 0)),
            .battery_mv = (uint16_t)A.batt.avg_mv, .dose_cg = A.brew.dose_cg };
        xSemaphoreGive(A.lock);

        ble_publish_live(&live, shown_cg, active);        /* the BLE calls stay outside our lock */
        if (render) { ble_publish_state(&st); ble_publish_battery(st.battery_pct); }
        if (have_summary) ble_publish_summary(&sw);

        if (render) ssd1306_flush(&fb);
        if (sleep_now) {
            if (m.shutting_down) vTaskDelay(pdMS_TO_TICKS(2000));
            go_to_sleep(why);
        }
        vTaskDelay(pdMS_TO_TICKS(UI_TICK_MS));
    }
}

void app_run(void)
{
    ESP_LOGI(TAG, "coffee-scale, idf %s", esp_get_idf_version());
    rtc_gpio_hold_dis(PIN_HX711_SCK);                /* undo the latch from a previous deep sleep */
    rtc_gpio_deinit(PIN_HX711_SCK);
    ESP_ERROR_CHECK(store_init());
    ESP_ERROR_CHECK(board_io_init());

    A.lock = xSemaphoreCreateMutex();
    store_load_settings(&A.set);
    A.have_cal = store_load_cal(&A.cal);
    if (!A.have_cal) { A.cal.offset = 0; A.cal.counts_per_kg = DEFAULT_CPK; ESP_LOGW(TAG, "no calibration saved"); }

    scale_chain_cfg_t cfg; scale_chain_default_cfg(&cfg);
    scale_chain_init(&A.chain, &cfg);
    scale_brew_init(&A.brew);
    scale_batt_init(&A.batt, 8);
    scale_batt_push(&A.batt, board_battery_mv() > 0 ? board_battery_mv() : 3900);
    A.last_activity_ms = now_ms();

    esp_err_t e = ssd1306_init(PIN_I2C_SDA, PIN_I2C_SCL, 0x3C, 400000);
    if (e != ESP_OK) ESP_LOGE(TAG, "OLED init failed: %s (wiring? address 0x3C vs 0x3D?)", esp_err_to_name(e));
    else apply_brightness();

    hx711_cfg_t hx = { .sck = PIN_HX711_SCK, .dout = PIN_HX711_DOUT };
    ESP_ERROR_CHECK(hx711_init(&hx));
    if (ble_start() != ESP_OK) ESP_LOGE(TAG, "BLE failed to start; the scale works without it");
    xTaskCreate(sample_task, "sample", 4096, NULL, 10, NULL);
    xTaskCreate(ui_task, "ui", 6144, NULL, 5, NULL);
}
