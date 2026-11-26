#include "sc_strum_task.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"
#include "sc_debug.h"
#include "sc_strum.h"
#include "sdkconfig.h"
#include "sevenchord_pins.h"

#if !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT
#include "esp_adc/adc_oneshot.h"
#endif

static const char *TAG = "sc_strum";

#if !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT

_Static_assert(CONFIG_FREERTOS_HZ >= 1000, "the 1 kHz strum sampling needs CONFIG_FREERTOS_HZ=1000");

#define DIAG_PERIOD_SAMPLES 200
#define ERROR_LOG_MASK 0x3F

static adc_oneshot_unit_handle_t s_adc;
static adc_channel_t s_chan_y;
#if CONFIG_SEVENCHORD_DIAG_INPUT_LOG
static adc_channel_t s_chan_x;
#endif
static sc_strum_config_t s_cfg;
static TaskHandle_t s_strum_task;

static sc_strum_config_t calibration_from_kconfig(void)
{
    sc_strum_config_t cfg = {
        .center = CONFIG_SEVENCHORD_STRUM_CENTER,
        .dead_zone = CONFIG_SEVENCHORD_STRUM_DEAD_ZONE,
        .hysteresis = CONFIG_SEVENCHORD_STRUM_HYSTERESIS,
        .iir_shift = CONFIG_SEVENCHORD_STRUM_IIR_SHIFT,
        .speed_min = (float)CONFIG_SEVENCHORD_STRUM_SPEED_MIN_X10 / 10.0f,
        .speed_max = (float)CONFIG_SEVENCHORD_STRUM_SPEED_MAX_X10 / 10.0f,
        .vel_min = CONFIG_SEVENCHORD_STRUM_VEL_MIN,
        .vel_max = CONFIG_SEVENCHORD_STRUM_VEL_MAX,
    };
    return cfg;
}

static void strum_task(void *arg)
{
    (void)arg;
    sc_strum_t st;
    if (sc_strum_init(&st, &s_cfg) != SC_OK) { /* validated in start(); defensive */
        ESP_LOGE(TAG, "strum init failed");
        vTaskDelete(NULL);
        return;
    }

    uint32_t read_errors = 0;
    uint32_t dropped = 0;
    unsigned diag_count = 0;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        vTaskDelayUntil(&last_wake, 1);

        const uint32_t sample_us = sc_now_us();
        int raw = 0;
        const esp_err_t err = adc_oneshot_read(s_adc, s_chan_y, &raw);
        if (err != ESP_OK) {
            read_errors++;
            if ((read_errors & ERROR_LOG_MASK) == 1) {
                ESP_LOGW(TAG, "ADC read failed (%s), %u error(s) so far", esp_err_to_name(err),
                         (unsigned)read_errors);
            }
            continue;
        }
        if (raw < 0) {
            raw = 0;
        }

        const uint32_t now = sc_now_ms();
        sc_strum_event_t events[SC_STRUM_MAX_EVENTS];
        const size_t n = sc_strum_update(&st, (uint16_t)raw, now, events);
        if (n > 0) {
            sc_dbg_latency_rise();
        }
        for (size_t i = 0; i < n; i++) {
            const gesture_event_t g = {
                .type = SC_GESTURE_STRUM, .string = events[i].string, .velocity = events[i].velocity, .ms = now,
                .t_us = sample_us};
            if (xQueueSend(g_q_gesture, &g, 0) != pdTRUE) {
                dropped++;
                if ((dropped & ERROR_LOG_MASK) == 1) {
                    ESP_LOGW(TAG, "gesture queue full, %u gesture(s) dropped", (unsigned)dropped);
                }
            }
        }

#if CONFIG_SEVENCHORD_DIAG_INPUT_LOG
        if (++diag_count >= DIAG_PERIOD_SAMPLES) {
            diag_count = 0;
            int raw_x = -1;
            (void)adc_oneshot_read(s_adc, s_chan_x, &raw_x);
            ESP_LOGI(TAG, "diag y_raw=%d y_filtered=%u x_raw=%d adc_errors=%u", raw,
                     (unsigned)sc_strum_filtered(&st), raw_x, (unsigned)read_errors);
        }
#else
        (void)diag_count;
#endif
    }
}

esp_err_t sc_strum_task_start(void)
{
    s_cfg = calibration_from_kconfig();
    if (sc_strum_config_validate(&s_cfg) != SC_OK) {
        ESP_LOGE(TAG, "invalid strum calibration (center=%u dead_zone=%u hysteresis=%u): the hysteresis must "
                      "fit inside the dead zone and one zone, and six zones must fit on each side",
                 (unsigned)s_cfg.center, (unsigned)s_cfg.dead_zone, (unsigned)s_cfg.hysteresis);
        return ESP_ERR_INVALID_ARG;
    }

    adc_unit_t unit = ADC_UNIT_1;
    esp_err_t err = adc_oneshot_io_to_channel(SC_PIN_JOY_Y, &unit, &s_chan_y);
    if (err != ESP_OK || unit != ADC_UNIT_1) {
        ESP_LOGE(TAG, "GPIO %d is not an ADC1 pin", SC_PIN_JOY_Y);
        return ESP_ERR_INVALID_ARG;
    }
    const adc_oneshot_unit_init_cfg_t unit_cfg = {.unit_id = ADC_UNIT_1, .ulp_mode = ADC_ULP_MODE_DISABLE};
    err = adc_oneshot_new_unit(&unit_cfg, &s_adc);
    if (err != ESP_OK) {
        return err;
    }
    const adc_oneshot_chan_cfg_t chan_cfg = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    err = adc_oneshot_config_channel(s_adc, s_chan_y, &chan_cfg);
    if (err != ESP_OK) {
        return err;
    }
#if CONFIG_SEVENCHORD_DIAG_INPUT_LOG
    adc_unit_t unit_x = ADC_UNIT_1;
    if (adc_oneshot_io_to_channel(SC_PIN_JOY_X, &unit_x, &s_chan_x) == ESP_OK && unit_x == ADC_UNIT_1) {
        (void)adc_oneshot_config_channel(s_adc, s_chan_x, &chan_cfg);
    }
#endif

    if (xTaskCreatePinnedToCore(strum_task, "strum", SC_STACK_STRUM, NULL, SC_PRIO_STRUM, &s_strum_task,
                                SC_CORE_SENSORS) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    sc_app_register_task(s_strum_task, "strum");
    return ESP_OK;
}

#else /* simulation: no ADC, the script injects gestures */

esp_err_t sc_strum_task_start(void)
{
    ESP_LOGI(TAG, "SIM: no ADC, strum gestures come from the scripted input");
    return ESP_OK;
}

#endif
