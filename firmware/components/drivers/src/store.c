#include "store.h"
#include "nvs_flash.h"
#include "nvs.h"

#define NS "scale"

esp_err_t store_init(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        e = nvs_flash_init();
    }
    return e;
}

static bool get_blob(const char *key, void *p, size_t n)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return false;
    size_t len = n;
    bool ok = nvs_get_blob(h, key, p, &len) == ESP_OK && len == n;
    nvs_close(h);
    return ok;
}

static esp_err_t set_blob(const char *key, const void *p, size_t n)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open(NS, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_blob(h, key, p, n);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e;
}

bool store_load_cal(scale_cal_t *cal) { return get_blob("cal", cal, sizeof *cal) && cal->counts_per_kg != 0; }
esp_err_t store_save_cal(const scale_cal_t *cal) { return set_blob("cal", cal, sizeof *cal); }

void store_load_settings(scale_settings_t *s)
{
    scale_settings_t t;
    if (get_blob("set", &t, sizeof t) && t.auto_off_idx < 4 && t.brightness < 3 && t.units < 2) *s = t;
    else scale_settings_default(s);
}

esp_err_t store_save_settings(const scale_settings_t *s) { return set_blob("set", s, sizeof *s); }
