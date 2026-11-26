#include <stdint.h>

#include "esp_app_desc.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "sc_app.h"
#include "sc_buttons.h"
#include "sc_buzzer.h"
#include "sc_debug.h"
#include "sc_feedback.h"
#include "sc_strum_task.h"
#include "sdkconfig.h"
#include "sevenchord_core.h"

#if CONFIG_SEVENCHORD_BLE
#include "sevenchord_ble.h"
#endif

static const char *TAG = "sevenchord";

static void log_chord_table(void)
{
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        uint8_t triad[SC_CHORD_TRIAD_SIZE];
        if (sc_chord_triad((sc_chord_t)c, triad) != SC_OK) {
            ESP_LOGE(TAG, "chord table: invalid chord index %d", c);
            continue;
        }
        ESP_LOGI(TAG, "chord %s: MIDI notes %u %u %u", sc_chord_name((sc_chord_t)c),
                 (unsigned)triad[0], (unsigned)triad[1], (unsigned)triad[2]);
    }
}

void app_main(void)
{
    const esp_app_desc_t *app = esp_app_get_description();

    ESP_LOGI(TAG, "SevenChord firmware %s starting (%s)", app->version, app->project_name);
    ESP_LOGI(TAG, "ESP-IDF %s", esp_get_idf_version());
    log_chord_table();

    esp_err_t err = sc_app_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "application init failed: %s", esp_err_to_name(err));
        return;
    }

    /* The buzzer is a convenience: without it the instrument still works silently. */
    err = sc_buzzer_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "buzzer unavailable: %s", esp_err_to_name(err));
    }
    err = sc_dbg_latency_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "latency probe pin unavailable: %s", esp_err_to_name(err));
    }
    err = sc_feedback_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "feedback task failed: %s", esp_err_to_name(err));
    }

    err = sc_buttons_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "buttons failed to start: %s", esp_err_to_name(err));
    }

    err = sc_strum_task_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "strum task unavailable (BUTTON mode keeps working): %s", esp_err_to_name(err));
    }

#if CONFIG_SEVENCHORD_BLE
    err = sevenchord_ble_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "BLE MIDI start failed: %s", esp_err_to_name(err));
    }
#endif
}
