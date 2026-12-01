#include <stdint.h>

#include "esp_app_desc.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "sc_app.h"
#include "sc_bench.h"
#include "sc_buttons.h"
#include "sc_buzzer.h"
#include "sc_debug.h"
#include "sc_engine_task.h"
#include "sc_feedback.h"
#include "sc_hit_task.h"
#include "sc_midi_tx.h"
#include "sc_sim.h"
#include "sc_strum_task.h"
#include "sdkconfig.h"
#if CONFIG_SEVENCHORD_LIVE_VIEW
#include "sc_live_view.h"
#endif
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
        ESP_LOGI(TAG, "chord %s: MIDI notes %u %u %u", sc_chord_name((sc_chord_t)c), (unsigned)triad[0],
                 (unsigned)triad[1], (unsigned)triad[2]);
    }
}

/* Why the chip started: essential to tell a power-up from a brown-out or a watchdog. */
static const char *reset_reason_name(esp_reset_reason_t r)
{
    switch (r) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "external pin";
    case ESP_RST_SW: return "software restart";
    case ESP_RST_PANIC: return "panic (exception or abort)";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "other watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep wake-up";
    case ESP_RST_BROWNOUT: return "BROWN-OUT (supply dropped)";
    case ESP_RST_SDIO: return "SDIO";
    default: return "unknown";
    }
}

/* Log a failed optional subsystem and keep going: one missing part must not stop the rest. */
static void report(const char *what, esp_err_t err)
{
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "%s failed: %s", what, esp_err_to_name(err));
    }
}

void app_main(void)
{
    const esp_app_desc_t *app = esp_app_get_description();

    ESP_LOGI(TAG, "SevenChord firmware %s starting (%s)", app->version, app->project_name);
    ESP_LOGI(TAG, "ESP-IDF %s", esp_get_idf_version());
    ESP_LOGI(TAG, "reset reason: %s", reset_reason_name(esp_reset_reason()));
    log_chord_table();

    esp_err_t err = sc_app_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "application init failed: %s", esp_err_to_name(err));
        return;
    }

    /* Consumers first: the engine's queue set requires empty queues, and the transmit task must be
     * ready before the engine produces. The buzzer is a convenience; without it the instrument
     * still works silently. */
    report("buzzer", sc_buzzer_init());
#if CONFIG_SEVENCHORD_LIVE_VIEW
    report("USB live view", sc_live_view_start());
#endif
    report("latency probe pin", sc_dbg_latency_init());
    err = sc_midi_tx_start();
    report("midi_tx", err);
    if (err == ESP_OK) {
        err = sc_engine_task_start();
        report("chord_engine", err);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "the instrument cannot run without midi_tx and chord_engine");
        return;
    }

    report("feedback", sc_feedback_start());
#if CONFIG_SEVENCHORD_BENCH_SCRIPT
    /* Board with nothing wired: the script replaces keys, joystick and hit sensors. */
    report("bench script", sc_bench_start());
#else
    report("buttons", sc_buttons_start());
    report("strum (BUTTON mode keeps working)", sc_strum_task_start());
    report("optional hit sensor", sc_hit_task_start());
#endif
    report("simulation input", sc_sim_start());

#if CONFIG_SEVENCHORD_BLE
    report("BLE MIDI", sevenchord_ble_start());
#endif
    ESP_LOGI(TAG, "instrument ready");
}
