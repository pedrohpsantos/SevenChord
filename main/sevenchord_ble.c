#include "sevenchord_ble.h"

#include <stdbool.h>
#include <string.h>

#include "esp_ble_conn_mgr.h"
#include "esp_ble_midi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"

#define SC_BLE_DEVICE_NAME "SevenChord"

static const char *TAG = "sevenchord_ble";

/*
 * Handler of the MIDI I/O characteristic. A write carries a BLE-MIDI event
 * packet and is forwarded to the ble_midi parser. A read returns an empty
 * value, as the BLE-MIDI specification requires; ble_conn_mgr copes with a
 * NULL buffer of length zero.
 */
static esp_err_t midi_io_cb(const uint8_t *inbuf, uint16_t inlen, uint8_t **outbuf,
                            uint16_t *outlen, void *priv_data, uint8_t *att_status)
{
    (void)priv_data;

    *outbuf = NULL;
    *outlen = 0;
    *att_status = ESP_IOT_ATT_SUCCESS;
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

static void ble_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;

    switch (id) {
    case ESP_BLE_CONN_EVENT_STARTED:
        ESP_LOGI(TAG, "advertising as %s", SC_BLE_DEVICE_NAME);
        break;
    case ESP_BLE_CONN_EVENT_CONNECTED:
        ESP_LOGI(TAG, "host connected");
        break;
    case ESP_BLE_CONN_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "host disconnected");
        (void)esp_ble_midi_set_notify_enabled(false);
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
            }
        }
        break;
    }
    default:
        break;
    }
}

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

    err = esp_ble_conn_add_svc(&s_midi_svc);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "add midi service failed: %s", esp_err_to_name(err));
        goto err_conn_deinit;
    }

    err = esp_ble_midi_profile_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "midi profile init failed: %s", esp_err_to_name(err));
        goto err_remove_svc;
    }

    err = esp_ble_conn_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "conn start failed: %s", esp_err_to_name(err));
        goto err_profile_deinit;
    }
    return ESP_OK;

err_profile_deinit:
    (void)esp_ble_midi_profile_deinit();
err_remove_svc:
    (void)esp_ble_conn_remove_svc(&s_midi_svc);
err_conn_deinit:
    (void)esp_ble_conn_deinit();
err_unregister:
    (void)esp_event_handler_unregister(BLE_CONN_MGR_EVENTS, ESP_EVENT_ANY_ID, ble_event_handler);
    return err;
}
