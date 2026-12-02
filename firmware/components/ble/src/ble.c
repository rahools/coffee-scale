#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include "nvs_flash.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "ble.h"

static const char *TAG = "ble";

void ble_store_config_init(void);

/* Custom service c0ffee00-5ca1-4e00-a000-0000000000NN (NimBLE wants the bytes little-endian). */
#define CS_UUID(n) BLE_UUID128_DECLARE((n), 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x00, 0x4e, 0xa1, 0x5c, 0x00, 0xee, 0xff, 0xc0)
#define CS_SERVICE 0x01
#define CS_LIVE    0x02
#define CS_STATE   0x03
#define CS_COMMAND 0x04
#define CS_SUMMARY 0x05

#define ATT_APP_ERR 0x80          /* application error range: 0x80 + scale_proto_err_t */

enum { SUB_LIVE = 1, SUB_STATE = 2, SUB_SUMMARY = 4, SUB_DECENT = 8, SUB_BATT = 16 };

typedef struct { bool used; uint16_t handle; uint8_t subs; } link_t;

static struct {
    SemaphoreHandle_t lock;
    QueueHandle_t cmds;
    link_t link[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];
    uint8_t live[SCALE_LIVE_LEN], state[SCALE_STATE_LEN], summary[SCALE_SUMMARY_LEN], battery;
    scale_pace_t pace_live, pace_decent;
    uint8_t seq;
    uint8_t own_addr_type;
    bool started;
} S;

static uint16_t h_live, h_state, h_command, h_summary, h_decent_read, h_decent_write, h_batt;

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

/* ---------------- links ---------------- */
static link_t *link_find(uint16_t h)
{
    for (int i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; i++) if (S.link[i].used && S.link[i].handle == h) return &S.link[i];
    return NULL;
}

int ble_client_count(void)
{
    int n = 0;
    xSemaphoreTake(S.lock, portMAX_DELAY);
    for (int i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; i++) n += S.link[i].used;
    xSemaphoreGive(S.lock);
    return n;
}

/* Copy the connection handles that subscribed to `bit`, so notifies happen without holding our lock
 * (the host task takes its own lock first and then ours in the access callbacks). */
static int subscribers(uint8_t bit, uint16_t *out)
{
    int n = 0;
    xSemaphoreTake(S.lock, portMAX_DELAY);
    for (int i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; i++)
        if (S.link[i].used && (S.link[i].subs & bit)) out[n++] = S.link[i].handle;
    xSemaphoreGive(S.lock);
    return n;
}

static void notify(uint8_t bit, uint16_t attr, const uint8_t *d, size_t len)
{
    uint16_t hs[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];
    int n = subscribers(bit, hs);
    for (int i = 0; i < n; i++) {
        struct os_mbuf *om = ble_hs_mbuf_from_flat(d, len);
        if (!om) return;                                   /* out of mbufs: drop this frame */
        if (ble_gatts_notify_custom(hs[i], attr, om) != 0) { /* link gone or congested: the next frame replaces it */ }
    }
}

/* ---------------- GATT ---------------- */
static int chr_read(const uint8_t *data, size_t len, struct ble_gatt_access_ctxt *ctxt)
{
    uint8_t tmp[SCALE_LIVE_LEN > SCALE_SUMMARY_LEN ? SCALE_LIVE_LEN : SCALE_SUMMARY_LEN];
    xSemaphoreTake(S.lock, portMAX_DELAY);
    memcpy(tmp, data, len);
    xSemaphoreGive(S.lock);
    return os_mbuf_append(ctxt->om, tmp, len) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

static int access_cb(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)attr;
    switch ((intptr_t)arg) {
    case CS_LIVE:    return chr_read(S.live, sizeof S.live, ctxt);
    case CS_STATE:   return chr_read(S.state, sizeof S.state, ctxt);
    case CS_SUMMARY: return chr_read(S.summary, sizeof S.summary, ctxt);
    case 0x2A19: {                                         /* battery level */
        uint8_t b[1]; xSemaphoreTake(S.lock, portMAX_DELAY); b[0] = S.battery; xSemaphoreGive(S.lock);
        return os_mbuf_append(ctxt->om, b, 1) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    case CS_COMMAND: {
        if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
        uint8_t buf[8]; uint16_t n = 0;
        if (OS_MBUF_PKTLEN(ctxt->om) > sizeof buf) return ATT_APP_ERR + SCALE_PROTO_ERR_LEN;
        if (ble_hs_mbuf_to_flat(ctxt->om, buf, sizeof buf, &n) != 0) return BLE_ATT_ERR_UNLIKELY;
        scale_cmd_t c;
        scale_proto_err_t e = scale_cmd_parse(buf, n, &c);
        if (e != SCALE_PROTO_OK) return ATT_APP_ERR + e;
        if (xQueueSend(S.cmds, &c, 0) != pdTRUE) return BLE_ATT_ERR_INSUFFICIENT_RES;
        return 0;
    }
    case 0xFFF4:                                           /* Decent: read returns an idle weight frame */
        if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) { uint8_t b[SCALE_DECENT_LEN]; scale_decent_weight(b, 0, false); return os_mbuf_append(ctxt->om, b, sizeof b) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES; }
        return BLE_ATT_ERR_UNLIKELY;
    case 0x36F5: {                                         /* Decent: commands */
        uint8_t buf[16]; uint16_t n = 0;
        if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
        if (OS_MBUF_PKTLEN(ctxt->om) > sizeof buf || ble_hs_mbuf_to_flat(ctxt->om, buf, sizeof buf, &n) != 0) return BLE_ATT_ERR_UNLIKELY;
        scale_decent_cmd_t d = scale_decent_parse(buf, n);
        scale_cmd_t c;
        if (scale_decent_to_cmd(d, &c) && xQueueSend(S.cmds, &c, 0) != pdTRUE) return BLE_ATT_ERR_INSUFFICIENT_RES;
        if (d == SCALE_DECENT_TARE) {                      /* the real scale confirms every tare */
            uint8_t ack[SCALE_DECENT_LEN];
            scale_decent_tare_ack(ack, buf[2]);
            struct os_mbuf *om = ble_hs_mbuf_from_flat(ack, sizeof ack);
            link_t *l = NULL; xSemaphoreTake(S.lock, portMAX_DELAY); l = link_find(conn); bool sub = l && (l->subs & SUB_DECENT); xSemaphoreGive(S.lock);
            if (om && sub) ble_gatts_notify_custom(conn, h_decent_read, om); else if (om) os_mbuf_free_chain(om);
        }
        return 0;                                          /* unknown Decent commands (LED, heartbeat) are accepted and ignored */
    }
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static const struct ble_gatt_svc_def gatt_svcs[] = {
    { .type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = CS_UUID(CS_SERVICE),
      .characteristics = (struct ble_gatt_chr_def[]) {
        { .uuid = CS_UUID(CS_LIVE),    .access_cb = access_cb, .arg = (void *)CS_LIVE,    .val_handle = &h_live,
          .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY },
        { .uuid = CS_UUID(CS_STATE),   .access_cb = access_cb, .arg = (void *)CS_STATE,   .val_handle = &h_state,
          .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY },
        { .uuid = CS_UUID(CS_COMMAND), .access_cb = access_cb, .arg = (void *)CS_COMMAND, .val_handle = &h_command,
          .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC },        /* encrypted (bonded) links only */
        { .uuid = CS_UUID(CS_SUMMARY), .access_cb = access_cb, .arg = (void *)CS_SUMMARY, .val_handle = &h_summary,
          .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY },
        { 0 } } },
    { .type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = BLE_UUID16_DECLARE(0x180F),
      .characteristics = (struct ble_gatt_chr_def[]) {
        { .uuid = BLE_UUID16_DECLARE(0x2A19), .access_cb = access_cb, .arg = (void *)0x2A19, .val_handle = &h_batt,
          .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY },
        { 0 } } },
#if BLE_DECENT_COMPAT
    { .type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = BLE_UUID16_DECLARE(0xFFF0),
      .characteristics = (struct ble_gatt_chr_def[]) {
        { .uuid = BLE_UUID16_DECLARE(0xFFF4), .access_cb = access_cb, .arg = (void *)0xFFF4, .val_handle = &h_decent_read,
          .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY },
        { .uuid = BLE_UUID16_DECLARE(0x36F5), .access_cb = access_cb, .arg = (void *)0x36F5, .val_handle = &h_decent_write,
          .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP },
        { 0 } } },
#endif
    { 0 }
};

/* ---------------- advertising and GAP ---------------- */
static int gap_event(struct ble_gap_event *ev, void *arg);

static void advertise(void)
{
    if (ble_gap_adv_active()) return;
    if (ble_client_count() >= CONFIG_BT_NIMBLE_MAX_CONNECTIONS) return;
    static const ble_uuid128_t cs = BLE_UUID128_INIT(CS_SERVICE, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x00, 0x4e, 0xa1, 0x5c, 0x00, 0xee, 0xff, 0xc0);
    static const ble_uuid16_t dc = BLE_UUID16_INIT(0xFFF0);
    struct ble_hs_adv_fields f; memset(&f, 0, sizeof f);
    f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    f.uuids128 = &cs; f.num_uuids128 = 1; f.uuids128_is_complete = 1;
#if BLE_DECENT_COMPAT
    f.uuids16 = &dc; f.num_uuids16 = 1; f.uuids16_is_complete = 1;
#else
    (void)dc;
#endif
    int rc = ble_gap_adv_set_fields(&f);
    if (rc) { ESP_LOGE(TAG, "adv fields rc=%d", rc); return; }
    struct ble_hs_adv_fields r; memset(&r, 0, sizeof r);          /* the name goes in the scan response: the 31-byte advert is full */
    const char *name = ble_svc_gap_device_name();
    r.name = (const uint8_t *)name; r.name_len = strlen(name); r.name_is_complete = 1;
    rc = ble_gap_adv_rsp_set_fields(&r);
    if (rc) { ESP_LOGE(TAG, "scan rsp rc=%d", rc); return; }
    struct ble_gap_adv_params p; memset(&p, 0, sizeof p);
    p.conn_mode = BLE_GAP_CONN_MODE_UND; p.disc_mode = BLE_GAP_DISC_MODE_GEN;
    p.itvl_min = BLE_GAP_ADV_ITVL_MS(400); p.itvl_max = BLE_GAP_ADV_ITVL_MS(500);
    rc = ble_gap_adv_start(S.own_addr_type, NULL, BLE_HS_FOREVER, &p, gap_event, NULL);
    if (rc) ESP_LOGE(TAG, "adv start rc=%d", rc);
}

static void drop_link(uint16_t h)
{
    xSemaphoreTake(S.lock, portMAX_DELAY);
    link_t *l = link_find(h);
    if (l) l->used = false;
    xSemaphoreGive(S.lock);
}

static int gap_event(struct ble_gap_event *ev, void *arg)
{
    (void)arg;
    switch (ev->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (ev->connect.status == 0) {
            xSemaphoreTake(S.lock, portMAX_DELAY);
            for (int i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; i++)
                if (!S.link[i].used) { S.link[i] = (link_t){ true, ev->connect.conn_handle, 0 }; break; }
            xSemaphoreGive(S.lock);
            ESP_LOGI(TAG, "connected, handle %d, now %d link(s)", ev->connect.conn_handle, ble_client_count());
        }
        advertise();                                           /* more room? keep advertising so a second client can join */
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        drop_link(ev->disconnect.conn.conn_handle);
        ESP_LOGI(TAG, "disconnected (reason %d), %d link(s)", ev->disconnect.reason, ble_client_count());
        advertise();
        break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        advertise();
        break;
    case BLE_GAP_EVENT_SUBSCRIBE: {
        uint8_t bit = 0;
        uint16_t a = ev->subscribe.attr_handle;
        if (a == h_live) bit = SUB_LIVE; else if (a == h_state) bit = SUB_STATE; else if (a == h_summary) bit = SUB_SUMMARY;
        else if (a == h_decent_read) bit = SUB_DECENT; else if (a == h_batt) bit = SUB_BATT;
        xSemaphoreTake(S.lock, portMAX_DELAY);
        link_t *l = link_find(ev->subscribe.conn_handle);
        if (l && bit) { if (ev->subscribe.cur_notify) l->subs |= bit; else l->subs &= (uint8_t)~bit; }
        xSemaphoreGive(S.lock);
        break;
    }
    case BLE_GAP_EVENT_ENC_CHANGE:
        ESP_LOGI(TAG, "encryption change, status %d", ev->enc_change.status);
        break;
    case BLE_GAP_EVENT_REPEAT_PAIRING: {                       /* a known peer re-pairs (phone reset): replace the old bond */
        struct ble_gap_conn_desc d;
        if (ble_gap_conn_find(ev->repeat_pairing.conn_handle, &d) == 0) ble_store_util_delete_peer(&d.peer_id_addr);
        return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    case BLE_GAP_EVENT_MTU:
        ESP_LOGI(TAG, "mtu %d", ev->mtu.value);
        break;
    default:
        break;
    }
    return 0;
}

static void on_sync(void)
{
    int rc = ble_hs_util_ensure_addr(0);
    if (rc == 0) rc = ble_hs_id_infer_auto(0, &S.own_addr_type);
    if (rc) { ESP_LOGE(TAG, "no BLE address, rc=%d", rc); return; }
    advertise();
}

static void on_reset(int reason) { ESP_LOGW(TAG, "host reset, reason %d", reason); }

static void host_task(void *p)
{
    (void)p;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t ble_start(void)
{
    if (S.started) return ESP_OK;
    S.lock = xSemaphoreCreateMutex();
    S.cmds = xQueueCreate(8, sizeof(scale_cmd_t));
    scale_state_t st = { .version = SCALE_PROTO_VERSION };
    scale_state_encode(&st, S.state);
    S.battery = 100;

    esp_err_t e = nimble_port_init();
    if (e != ESP_OK) return e;
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;          /* "just works" pairing with LE Secure Connections */
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;

    ble_svc_gap_init();
    ble_svc_gatt_init();
    int rc = ble_gatts_count_cfg(gatt_svcs);
    if (rc == 0) rc = ble_gatts_add_svcs(gatt_svcs);
    if (rc != 0) { ESP_LOGE(TAG, "gatt setup rc=%d", rc); return ESP_FAIL; }
    ble_svc_gap_device_name_set(BLE_DEVICE_NAME);
    ble_store_config_init();
    nimble_port_freertos_init(host_task);
    S.started = true;
    ESP_LOGI(TAG, "started as \"%s\" (decent compat %d, max links %d)", BLE_DEVICE_NAME, BLE_DECENT_COMPAT, CONFIG_BT_NIMBLE_MAX_CONNECTIONS);
    return ESP_OK;
}

void ble_stop(void)
{
    if (!S.started) return;
    ble_gap_adv_stop();
    uint16_t hs[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];
    int n = 0;
    xSemaphoreTake(S.lock, portMAX_DELAY);
    for (int i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; i++) if (S.link[i].used) hs[n++] = S.link[i].handle;
    xSemaphoreGive(S.lock);
    for (int i = 0; i < n; i++) ble_gap_terminate(hs[i], BLE_ERR_REM_USER_CONN_TERM);
}

/* ---------------- publishing ---------------- */
void ble_publish_live(const scale_live_t *l, int32_t shown_cg, bool active)
{
    if (!S.started) return;
    uint32_t t = now_ms();
    uint8_t live[SCALE_LIVE_LEN], dec[SCALE_DECENT_LEN];
    bool send_live = false, send_dec = false;

    xSemaphoreTake(S.lock, portMAX_DELAY);
    bool any = false;
    for (int i = 0; i < CONFIG_BT_NIMBLE_MAX_CONNECTIONS; i++) any |= S.link[i].used;
    if (any) {
        if (scale_pace_due(&S.pace_live, t, l->weight_cg, active, 0)) {
            scale_live_t f = *l; f.seq = S.seq++;
            scale_live_encode(&f, S.live);
            memcpy(live, S.live, sizeof live);
            send_live = true;
        }
        if (scale_pace_due(&S.pace_decent, t, shown_cg, false, 100)) {
            scale_decent_weight(dec, shown_cg, (l->flags & SCALE_LIVE_F_STABLE) != 0);
            send_dec = true;
        }
    }
    xSemaphoreGive(S.lock);
    if (send_live) notify(SUB_LIVE, h_live, live, sizeof live);
    if (send_dec) notify(SUB_DECENT, h_decent_read, dec, sizeof dec);
}

void ble_publish_state(const scale_state_t *s)
{
    if (!S.started) return;
    uint8_t b[SCALE_STATE_LEN];
    scale_state_encode(s, b);
    xSemaphoreTake(S.lock, portMAX_DELAY);
    bool changed = memcmp(b, S.state, sizeof b) != 0;
    if (changed) memcpy(S.state, b, sizeof b);
    xSemaphoreGive(S.lock);
    if (changed) notify(SUB_STATE, h_state, b, sizeof b);
}

void ble_publish_summary(const scale_summary_wire_t *w)
{
    if (!S.started) return;
    uint8_t b[SCALE_SUMMARY_LEN];
    scale_summary_encode(w, b);
    xSemaphoreTake(S.lock, portMAX_DELAY);
    memcpy(S.summary, b, sizeof b);
    xSemaphoreGive(S.lock);
    notify(SUB_SUMMARY, h_summary, b, sizeof b);
}

void ble_publish_battery(uint8_t pct)
{
    if (!S.started) return;
    xSemaphoreTake(S.lock, portMAX_DELAY);
    bool changed = S.battery != pct;
    S.battery = pct;
    xSemaphoreGive(S.lock);
    if (changed) notify(SUB_BATT, h_batt, &pct, 1);
}

bool ble_poll_cmd(scale_cmd_t *out)
{
    return S.started && xQueueReceive(S.cmds, out, 0) == pdTRUE;
}
