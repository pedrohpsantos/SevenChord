#include "sevenchord_ble.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "esp_ble_conn_mgr.h"
#include "esp_ble_midi.h"
#include "esp_bt.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs_flash.h"
#include "sc_app.h"
#include "sc_jingle.h"
#include "sdkconfig.h"
#include "sevenchord_core.h"

#define SC_BLE_DEVICE_NAME "SevenChord"

/*
 * SevenChord Live View GATT Service (Web Bluetooth telemetry + jingle control).
 * UUIDs stored in little-endian byte order as expected by NimBLE / ble_conn_mgr:
 *   Service: 7c0d0001-3800-4f53-8e00-736576656e63
 *   State:   7c0d0002-3800-4f53-8e00-736576656e63  (Read + Notify: "~V1 ...\n")
 *   Command: 7c0d0003-3800-4f53-8e00-736576656e63  (Write / Write-No-Rsp: "~J ...", "~R ...")
 */
#define SC_BLE_VIEW_SVC_UUID128 \
    {0x63, 0x6e, 0x65, 0x76, 0x65, 0x73, 0x00, 0x8e, 0x53, 0x4f, 0x00, 0x38, 0x01, 0x00, 0x0d, 0x7c}
#define SC_BLE_VIEW_STATE_UUID128 \
    {0x63, 0x6e, 0x65, 0x76, 0x65, 0x73, 0x00, 0x8e, 0x53, 0x4f, 0x00, 0x38, 0x02, 0x00, 0x0d, 0x7c}
#define SC_BLE_VIEW_CMD_UUID128 \
    {0x63, 0x6e, 0x65, 0x76, 0x65, 0x73, 0x00, 0x8e, 0x53, 0x4f, 0x00, 0x38, 0x03, 0x00, 0x0d, 0x7c}

static const char *TAG = "sevenchord_ble";

/*
 * Handler of the MIDI I/O characteristic. A write carries a BLE-MIDI event
 * packet and is forwarded to the ble_midi parser. A read returns an empty
 * value, as the BLE-MIDI specification requires; ble_conn_mgr copes with a
 * NULL buffer of length zero.
 */
static esp_err_t midi_io_cb(const uint8_t *inbuf, uint16_t inlen, uint8_t **outbuf, uint16_t *outlen, void *priv_data,
                            uint8_t *att_status)
{
    (void)priv_data;

    *outbuf = NULL;
    *outlen = 0;
    *att_status = ESP_IOT_ATT_SUCCESS;
    if (inbuf == NULL) {
        ESP_LOGI(TAG, "read request on MIDI characteristic");
    }
    if (inbuf != NULL && inlen > 0) {
        esp_ble_midi_on_bep_received(inbuf, inlen);
    }
    return ESP_OK;
}

static esp_ble_conn_character_t s_midi_chr = {
    .name = "midi_io",
    .type = BLE_CONN_UUID_TYPE_128,
    .flag = BLE_CONN_GATT_CHR_READ | BLE_CONN_GATT_CHR_WRITE_NO_RSP | BLE_CONN_GATT_CHR_NOTIFY,
    .uuid = {.uuid128 = BLE_MIDI_CHAR_UUID128},
    .uuid_fn = midi_io_cb,
};

static esp_ble_conn_svc_t s_midi_svc = {
    .type = BLE_CONN_UUID_TYPE_128,
    .nu_lookup_count = 1,
    .uuid = {.uuid128 = BLE_MIDI_SERVICE_UUID128},
    .nu_lookup = &s_midi_chr,
};

#if CONFIG_SEVENCHORD_LIVE_VIEW
#define SC_BLE_VIEW_FRAME_MAX 64u
#define SC_BLE_VIEW_CMD_MAX 31u
#define SC_BLE_VIEW_LOCK_MS 50u

static SemaphoreHandle_t s_view_lock;
static char s_view_frame[SC_BLE_VIEW_FRAME_MAX] = "~V1 1 -1 0 0 -1 -1 -1 -1 -1 -1 -1 -1 0\n";
static size_t s_view_len = 39u;
static volatile bool s_view_notify;
static uint32_t s_view_notify_errs;

static esp_err_t view_state_cb(const uint8_t *inbuf, uint16_t inlen, uint8_t **outbuf, uint16_t *outlen,
                               void *priv_data, uint8_t *att_status)
{
    (void)inbuf;
    (void)inlen;
    (void)priv_data;

    *outbuf = NULL;
    *outlen = 0;
    *att_status = ESP_IOT_ATT_SUCCESS;
    if (s_view_lock == NULL || xSemaphoreTake(s_view_lock, pdMS_TO_TICKS(SC_BLE_VIEW_LOCK_MS)) != pdTRUE) {
        return ESP_OK;
    }
    const size_t len = s_view_len;
    uint8_t *copy = (len > 0u) ? (uint8_t *)malloc(len) : NULL;
    if (copy != NULL) {
        memcpy(copy, s_view_frame, len);
        *outbuf = copy;
        *outlen = (uint16_t)len;
    }
    xSemaphoreGive(s_view_lock);
    return ESP_OK;
}

static esp_err_t view_cmd_cb(const uint8_t *inbuf, uint16_t inlen, uint8_t **outbuf, uint16_t *outlen, void *priv_data,
                             uint8_t *att_status)
{
    (void)priv_data;

    *outbuf = NULL;
    *outlen = 0;
    *att_status = ESP_IOT_ATT_SUCCESS;
    if (inbuf == NULL || inlen == 0u) {
        return ESP_OK;
    }
    char line[SC_BLE_VIEW_CMD_MAX + 1u];
    size_t len = (inlen < SC_BLE_VIEW_CMD_MAX) ? (size_t)inlen : SC_BLE_VIEW_CMD_MAX;
    memcpy(line, inbuf, len);
    while (len > 0u && (line[len - 1u] == '\n' || line[len - 1u] == '\r')) {
        len--;
    }
    line[len] = '\0';
    sc_jingle_cmd_t cmd;
    if (sc_jingle_parse_cmd(line, &cmd)) {
        sc_app_post_jingle_cmd(&cmd);
    }
    return ESP_OK;
}

static esp_ble_conn_character_t s_view_chrs[2] = {
    {
        .name = "view_state",
        .type = BLE_CONN_UUID_TYPE_128,
        .flag = BLE_CONN_GATT_CHR_READ | BLE_CONN_GATT_CHR_NOTIFY,
        .uuid = {.uuid128 = SC_BLE_VIEW_STATE_UUID128},
        .uuid_fn = view_state_cb,
    },
    {
        .name = "view_cmd",
        .type = BLE_CONN_UUID_TYPE_128,
        .flag = BLE_CONN_GATT_CHR_WRITE | BLE_CONN_GATT_CHR_WRITE_NO_RSP,
        .uuid = {.uuid128 = SC_BLE_VIEW_CMD_UUID128},
        .uuid_fn = view_cmd_cb,
    },
};

static esp_ble_conn_svc_t s_view_svc = {
    .type = BLE_CONN_UUID_TYPE_128,
    .nu_lookup_count = 2,
    .uuid = {.uuid128 = SC_BLE_VIEW_SVC_UUID128},
    .nu_lookup = s_view_chrs,
};
#endif /* CONFIG_SEVENCHORD_LIVE_VIEW */

#if CONFIG_SEVENCHORD_BLE_SELFTEST
#define SELFTEST_CHANNEL 0
#define SELFTEST_VELOCITY 100
#define SELFTEST_NOTE_MS 500

static esp_timer_handle_t s_selftest_off_timer;
static uint8_t s_selftest_notes[SC_CHORD_TRIAD_SIZE];

static void selftest_note_off(void *arg)
{
    (void)arg;
    for (int i = 0; i < SC_CHORD_TRIAD_SIZE; i++) {
        esp_err_t err =
            esp_ble_midi_send_note_off(SELFTEST_CHANNEL, s_selftest_notes[i], 0, esp_ble_midi_get_timestamp_ms());
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "selftest: note off %u failed: %s", (unsigned)s_selftest_notes[i], esp_err_to_name(err));
        }
    }
    ESP_LOGI(TAG, "selftest: note off sent");
}

static void selftest_send_chord(void)
{
    if (sc_chord_triad(SC_CHORD_C, s_selftest_notes) != SC_OK) {
        ESP_LOGE(TAG, "selftest: chord table lookup failed");
        return;
    }
    if (s_selftest_off_timer == NULL) {
        const esp_timer_create_args_t args = {
            .callback = selftest_note_off,
            .name = "sc_selftest_off",
        };
        esp_err_t err = esp_timer_create(&args, &s_selftest_off_timer);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "selftest: timer create failed: %s", esp_err_to_name(err));
            return;
        }
    } else {
        (void)esp_timer_stop(s_selftest_off_timer);
    }
    for (int i = 0; i < SC_CHORD_TRIAD_SIZE; i++) {
        esp_err_t err = esp_ble_midi_send_note_on(SELFTEST_CHANNEL, s_selftest_notes[i], SELFTEST_VELOCITY,
                                                  esp_ble_midi_get_timestamp_ms());
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "selftest: note on %u failed: %s", (unsigned)s_selftest_notes[i], esp_err_to_name(err));
            return;
        }
    }
    ESP_LOGI(TAG, "selftest: C major chord note on sent (%u %u %u)", (unsigned)s_selftest_notes[0],
             (unsigned)s_selftest_notes[1], (unsigned)s_selftest_notes[2]);
    esp_err_t err = esp_timer_start_once(s_selftest_off_timer, SELFTEST_NOTE_MS * 1000);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "selftest: note off timer start failed: %s", esp_err_to_name(err));
    }
}

static void selftest_midi_event(uint16_t timestamp_ms, esp_ble_midi_event_type_t event_type, const uint8_t *msg,
                                uint16_t msg_len)
{
    if (event_type != ESP_BLE_MIDI_EVENT_NORMAL || msg == NULL || msg_len == 0) {
        ESP_LOGW(TAG, "selftest: host midi event type %d without a message", (int)event_type);
        return;
    }
    ESP_LOGI(TAG, "selftest: host midi ts=%u len=%u status=0x%02x data1=%u data2=%u", (unsigned)timestamp_ms,
             (unsigned)msg_len, (unsigned)msg[0], (unsigned)(msg_len > 1 ? msg[1] : 0),
             (unsigned)(msg_len > 2 ? msg[2] : 0));
}
#endif /* CONFIG_SEVENCHORD_BLE_SELFTEST */

static void ble_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;

    switch (id) {
    case ESP_BLE_CONN_EVENT_STARTED: ESP_LOGI(TAG, "advertising as %s", SC_BLE_DEVICE_NAME); break;
    case ESP_BLE_CONN_EVENT_CONNECTED:
        ESP_LOGI(TAG, "host connected");
        sc_app_set_connected(true);
        break;
    case ESP_BLE_CONN_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "host disconnected");
        (void)esp_ble_midi_set_notify_enabled(false);
#if CONFIG_SEVENCHORD_LIVE_VIEW
        s_view_notify = false;
#endif
        sc_app_set_connected(false);
        sc_app_post_midi_link(false);
        break;
    case ESP_BLE_CONN_EVENT_CCCD_UPDATE: {
        /* This event is posted with the CCCD structure itself, not the union. */
        const esp_ble_conn_cccd_update_t *cccd = data;
        static const uint8_t midi_chr_uuid[BLE_UUID128_VAL_LEN] = BLE_MIDI_CHAR_UUID128;
        if (cccd->uuid_type == BLE_CONN_UUID_TYPE_128 &&
            memcmp(cccd->uuid.uuid128, midi_chr_uuid, sizeof(midi_chr_uuid)) == 0) {
            esp_err_t err = esp_ble_midi_set_notify_enabled(cccd->notify_enable);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "set notify failed: %s", esp_err_to_name(err));
            } else {
                ESP_LOGI(TAG, "midi notifications %s", cccd->notify_enable ? "enabled" : "disabled");
                sc_app_post_midi_link(cccd->notify_enable);
#if CONFIG_SEVENCHORD_BLE_SELFTEST
                if (cccd->notify_enable) {
                    selftest_send_chord();
                }
#endif
            }
        }
#if CONFIG_SEVENCHORD_LIVE_VIEW
        else if (cccd->uuid_type == BLE_CONN_UUID_TYPE_128) {
            static const uint8_t view_chr_uuid[BLE_UUID128_VAL_LEN] = SC_BLE_VIEW_STATE_UUID128;
            if (memcmp(cccd->uuid.uuid128, view_chr_uuid, sizeof(view_chr_uuid)) == 0) {
                s_view_notify = cccd->notify_enable;
                ESP_LOGI(TAG, "live view notifications %s", cccd->notify_enable ? "enabled" : "disabled");
            }
        }
#endif
        break;
    }
    default: break;
    }
}

#if !CONFIG_SEVENCHORD_BLE_TX_DEFAULT
/* Lower the radio power for advertising, scanning and the default level (used by connections
 * that have no level of their own). Per-connection levels cannot be set before a link exists.
 * It trades range for smaller current peaks. */
static void apply_tx_power(void)
{
#if CONFIG_SEVENCHORD_BLE_TX_0DBM
    const esp_power_level_t level = ESP_PWR_LVL_N0;
    const int dbm = 0;
#elif CONFIG_SEVENCHORD_BLE_TX_N6DBM
    const esp_power_level_t level = ESP_PWR_LVL_N6;
    const int dbm = -6;
#else
    const esp_power_level_t level = ESP_PWR_LVL_N12;
    const int dbm = -12;
#endif
    static const esp_ble_power_type_t types[] = {
        ESP_BLE_PWR_TYPE_DEFAULT,
        ESP_BLE_PWR_TYPE_ADV,
        ESP_BLE_PWR_TYPE_SCAN,
    };
    for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
        const esp_err_t err = esp_ble_tx_power_set(types[i], level);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "tx power type %d not set: %s", (int)types[i], esp_err_to_name(err));
        }
    }
    ESP_LOGI(TAG, "BLE transmit power set to %d dBm", dbm);
}
#endif

static esp_err_t nvs_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        err = nvs_flash_erase();
        if (err != ESP_OK) {
            return err;
        }
        err = nvs_flash_init();
    }
    return err;
}

esp_err_t sevenchord_ble_start(void)
{
    esp_err_t err = nvs_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs init failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "event loop failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_event_handler_register(BLE_CONN_MGR_EVENTS, ESP_EVENT_ANY_ID, ble_event_handler, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "event handler registration failed: %s", esp_err_to_name(err));
        return err;
    }

    static const uint8_t service_uuid[BLE_UUID128_VAL_LEN] = BLE_MIDI_SERVICE_UUID128;
    esp_ble_conn_config_t config = {0};
    memcpy(config.device_name, SC_BLE_DEVICE_NAME, sizeof(SC_BLE_DEVICE_NAME));
    config.include_service_uuid = 1;
    config.adv_uuid_type = BLE_CONN_UUID_TYPE_128;
    memcpy(config.adv_uuid128, service_uuid, sizeof(service_uuid));

    err = esp_ble_conn_init(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "conn init failed: %s", esp_err_to_name(err));
        goto err_unregister;
    }

#if !CONFIG_SEVENCHORD_BLE_TX_DEFAULT
    apply_tx_power();
#endif

    err = esp_ble_conn_add_svc(&s_midi_svc);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "add midi service failed: %s", esp_err_to_name(err));
        goto err_conn_deinit;
    }

#if CONFIG_SEVENCHORD_LIVE_VIEW
    s_view_lock = xSemaphoreCreateMutex();
    if (s_view_lock == NULL) {
        err = ESP_ERR_NO_MEM;
        goto err_remove_svc;
    }
    err = esp_ble_conn_add_svc(&s_view_svc);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "add live view service failed: %s", esp_err_to_name(err));
        goto err_view_lock;
    }
#endif

    err = esp_ble_midi_profile_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "midi profile init failed: %s", esp_err_to_name(err));
#if CONFIG_SEVENCHORD_LIVE_VIEW
        goto err_remove_view_svc;
#else
        goto err_remove_svc;
#endif
    }

#if CONFIG_SEVENCHORD_BLE_SELFTEST
    err = esp_ble_midi_register_event_cb(selftest_midi_event);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "selftest: event callback registration failed: %s", esp_err_to_name(err));
    }
#endif

    err = esp_ble_conn_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "conn start failed: %s", esp_err_to_name(err));
        goto err_profile_deinit;
    }
    return ESP_OK;

err_profile_deinit:
    (void)esp_ble_midi_profile_deinit();
#if CONFIG_SEVENCHORD_LIVE_VIEW
err_remove_view_svc:
    (void)esp_ble_conn_remove_svc(&s_view_svc);
err_view_lock:
    if (s_view_lock != NULL) {
        vSemaphoreDelete(s_view_lock);
        s_view_lock = NULL;
    }
#endif
err_remove_svc:
    (void)esp_ble_conn_remove_svc(&s_midi_svc);
err_conn_deinit:
    (void)esp_ble_conn_deinit();
err_unregister:
    (void)esp_event_handler_unregister(BLE_CONN_MGR_EVENTS, ESP_EVENT_ANY_ID, ble_event_handler);
    return err;
}

void sevenchord_ble_notify_view(const char *line, size_t len)
{
#if CONFIG_SEVENCHORD_LIVE_VIEW
    if (line == NULL || len == 0u || len >= SC_BLE_VIEW_FRAME_MAX) {
        return;
    }
    if (s_view_lock != NULL && xSemaphoreTake(s_view_lock, pdMS_TO_TICKS(SC_BLE_VIEW_LOCK_MS)) == pdTRUE) {
        memcpy(s_view_frame, line, len);
        s_view_frame[len] = '\0';
        s_view_len = len;
        xSemaphoreGive(s_view_lock);
    }
    if (!s_view_notify) {
        return;
    }
    uint16_t mtu = 23u;
    (void)esp_ble_conn_get_mtu(&mtu);
    size_t max_chunk = (mtu > 3u) ? (size_t)(mtu - 3u) : 20u;
    if (max_chunk > 180u) {
        max_chunk = 180u;
    }

    static const uint8_t view_chr_uuid[BLE_UUID128_VAL_LEN] = SC_BLE_VIEW_STATE_UUID128;
    for (size_t off = 0u; off < len; off += max_chunk) {
        const size_t chunk = (len - off < max_chunk) ? (len - off) : max_chunk;
        uint8_t chunk_buf[SC_BLE_VIEW_FRAME_MAX];
        memcpy(chunk_buf, line + off, chunk);
        esp_ble_conn_data_t pkt = {
            .type = BLE_CONN_UUID_TYPE_128,
            .write_conn_id = BLE_CONN_HANDLE_INVALID,
            .data = chunk_buf,
            .data_len = (uint16_t)chunk,
        };
        memcpy(pkt.uuid.uuid128, view_chr_uuid, sizeof(view_chr_uuid));
        const esp_err_t err = esp_ble_conn_notify(&pkt);
        if (err != ESP_OK) {
            s_view_notify_errs++;
            if ((s_view_notify_errs & 0x1Fu) == 1u) {
                ESP_LOGW(TAG, "live view notify failed (%s), %u error(s)", esp_err_to_name(err),
                         (unsigned)s_view_notify_errs);
            }
            break;
        }
    }
#else
    (void)line;
    (void)len;
#endif
}
