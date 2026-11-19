#include <stdint.h>

#include "esp_app_desc.h"
#include "esp_ble_midi.h"
#include "esp_log.h"
#include "esp_system.h"
#include "sevenchord_core.h"

/* Compile-time proof that the ble_midi public header resolves through REQUIRES. */
_Static_assert(BLE_MIDI_MAX_PKT_LEN >= 20, "BLE-MIDI packet buffer too small");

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
}
