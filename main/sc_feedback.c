#include "sc_feedback.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_buzzer.h"
#include "sc_config.h"
#include "sc_mix.h"
#include "sdkconfig.h"

static const char *TAG = "sc_feedback";
static TaskHandle_t s_task;

static const sc_beep_t k_link_up[] = {{1760, 120, 0}};
static const sc_beep_t k_link_down[] = {{220, 300, 0}};
/* Volume limits: two soft low beeps at minimum, two bright high beeps at maximum. */
static const sc_beep_t k_vol_limit_min[] = {{330, 55, 45}, {330, 55, 0}};
static const sc_beep_t k_vol_limit_max[] = {{1568, 55, 45}, {1568, 55, 0}};
/* One beep per position in the mode cycle: 1 STRUM, 2 STRUM minor, 3 single NOTE, 4 BUTTON (held chord). */
static const sc_beep_t k_mode[4] = {{880, 80, 80}, {880, 80, 80}, {880, 80, 80}, {880, 80, 0}};

#if CONFIG_SEVENCHORD_BUZZER_BOOT_JINGLE
/* C5 E5 G5 C6: lets the audio wiring be checked by ear with no host connected. */
static const sc_beep_t k_boot[] = {{523, 90, 20}, {659, 90, 20}, {784, 90, 20}, {1047, 160, 0}};
#endif

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

static void play_volume_chirp(bool up)
{
    const uint8_t vol = sc_app_get_volume_level();
    const uint16_t target_hz =
        sc_mix_volume_feedback_hz(vol, CONFIG_SEVENCHORD_VOLUME_MIN, CONFIG_SEVENCHORD_VOLUME_MAX);
    const uint16_t lead_hz =
        up ? (uint16_t)(((uint32_t)target_hz * 88u) / 100u) : (uint16_t)(((uint32_t)target_hz * 112u) / 100u);
    const sc_beep_t chirp[2] = {
        {.hz = lead_hz, .on_ms = 25u, .off_ms = 0u},
        {.hz = target_hz, .on_ms = 45u, .off_ms = 0u},
    };
    sc_buzzer_status_at_level(chirp, ARRAY_LEN(chirp), vol);
}

static void feedback_task(void *arg)
{
    (void)arg;
#if CONFIG_SEVENCHORD_BUZZER_BOOT_JINGLE
    sc_buzzer_status(k_boot, ARRAY_LEN(k_boot));
#endif
    for (;;) {
        const EventBits_t woke = xEventGroupWaitBits(g_sc_events,
                                                     SC_EVT_LINK_CHANGED | SC_EVT_MODE_CHANGED | SC_EVT_VOL_UP |
                                                         SC_EVT_VOL_DOWN | SC_EVT_VOL_LIMIT_MIN | SC_EVT_VOL_LIMIT_MAX,
                                                     pdTRUE, pdFALSE, portMAX_DELAY);
        const EventBits_t state = xEventGroupGetBits(g_sc_events);
        if ((woke & SC_EVT_LINK_CHANGED) != 0) {
            if ((state & SC_EVT_BLE_CONNECTED) != 0) {
                sc_buzzer_status(k_link_up, ARRAY_LEN(k_link_up));
            } else {
                sc_buzzer_status(k_link_down, ARRAY_LEN(k_link_down));
            }
        }
        if ((woke & SC_EVT_MODE_CHANGED) != 0) {
            const unsigned pos =
                ((state & SC_EVT_MODE_POS0) != 0 ? 1u : 0u) | ((state & SC_EVT_MODE_POS1) != 0 ? 2u : 0u);
            sc_buzzer_status(k_mode, pos + 1u); /* pos + 1 beeps */
        }
        if ((woke & SC_EVT_VOL_LIMIT_MIN) != 0) {
            sc_buzzer_status_at_level(k_vol_limit_min, ARRAY_LEN(k_vol_limit_min), 0u);
        } else if ((woke & SC_EVT_VOL_LIMIT_MAX) != 0) {
            sc_buzzer_status_at_level(k_vol_limit_max, ARRAY_LEN(k_vol_limit_max), sc_app_get_volume_level());
        } else if ((woke & SC_EVT_VOL_UP) != 0) {
            play_volume_chirp(true);
        } else if ((woke & SC_EVT_VOL_DOWN) != 0) {
            play_volume_chirp(false);
        }
    }
}

esp_err_t sc_feedback_start(void)
{
    /* Announce the initial state (disconnected) as soon as the task runs. */
    xEventGroupSetBits(g_sc_events, SC_EVT_LINK_CHANGED);
    if (xTaskCreate(feedback_task, "feedback", SC_STACK_FEEDBACK, NULL, SC_PRIO_FEEDBACK, &s_task) != pdPASS) {
        ESP_LOGE(TAG, "cannot create the feedback task");
        return ESP_ERR_NO_MEM;
    }
    sc_app_register_task(s_task, "feedback");
    return ESP_OK;
}
