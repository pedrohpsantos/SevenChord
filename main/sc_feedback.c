#include "sc_feedback.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_buzzer.h"
#include "sc_config.h"
#include "sdkconfig.h"
#if CONFIG_SEVENCHORD_SPEAKER_TONE
#include "sc_speaker.h"
#endif

static const char *TAG = "sc_feedback";
static TaskHandle_t s_task;

static const sc_beep_t k_link_up[] = {{1760, 120, 0}};
static const sc_beep_t k_link_down[] = {{220, 300, 0}};
/* Volume buttons: a short high beep for "+", a short low one for "-", two low beeps at the limit. */
static const sc_beep_t k_vol_up[] = {{1320, 40, 0}};
static const sc_beep_t k_vol_down[] = {{660, 40, 0}};
static const sc_beep_t k_vol_limit[] = {{330, 60, 50}, {330, 60, 0}};
/* One beep per position in the mode cycle: 1 STRUM, 2 STRUM minor, 3 single NOTE, 4 BUTTON (held chord). */
static const sc_beep_t k_mode[4] = {{880, 80, 80}, {880, 80, 80}, {880, 80, 80}, {880, 80, 0}};

#if CONFIG_SEVENCHORD_BUZZER_BOOT_JINGLE && !CONFIG_SEVENCHORD_SPEAKER_TONE
/* C5 E5 G5 C6: lets the buzzer wiring be checked by ear with no host connected. */
static const sc_beep_t k_boot[] = {{523, 90, 20}, {659, 90, 20}, {784, 90, 20}, {1047, 160, 0}};
#endif

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

static void feedback_task(void *arg)
{
    (void)arg;
#if CONFIG_SEVENCHORD_BUZZER_BOOT_JINGLE && CONFIG_SEVENCHORD_SPEAKER_TONE
    sc_speaker_boot_chord();
#elif CONFIG_SEVENCHORD_BUZZER_BOOT_JINGLE
    sc_buzzer_status(k_boot, ARRAY_LEN(k_boot));
#endif
    for (;;) {
        const EventBits_t woke = xEventGroupWaitBits(
            g_sc_events, SC_EVT_LINK_CHANGED | SC_EVT_MODE_CHANGED | SC_EVT_VOL_UP | SC_EVT_VOL_DOWN | SC_EVT_VOL_LIMIT,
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
        if ((woke & SC_EVT_VOL_LIMIT) != 0) {
            sc_buzzer_status(k_vol_limit, ARRAY_LEN(k_vol_limit));
        } else if ((woke & SC_EVT_VOL_UP) != 0) {
            sc_buzzer_status(k_vol_up, ARRAY_LEN(k_vol_up));
        } else if ((woke & SC_EVT_VOL_DOWN) != 0) {
            sc_buzzer_status(k_vol_down, ARRAY_LEN(k_vol_down));
        }
    }
}

esp_err_t sc_feedback_start(void)
{
    /* Announce the initial state (disconnected) as soon as the task runs. */
#if !CONFIG_SEVENCHORD_SPEAKER_TONE || CONFIG_SEVENCHORD_BLE
    xEventGroupSetBits(g_sc_events, SC_EVT_LINK_CHANGED);
#endif
    if (xTaskCreate(feedback_task, "feedback", SC_STACK_FEEDBACK, NULL, SC_PRIO_FEEDBACK, &s_task) != pdPASS) {
        ESP_LOGE(TAG, "cannot create the feedback task");
        return ESP_ERR_NO_MEM;
    }
    sc_app_register_task(s_task, "feedback");
    return ESP_OK;
}
