#include "sc_strum_task.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"
#include "sc_debug.h"
#include "sc_strum.h"
#include "sc_dir.h"
#include "sc_xsel.h"
#include "sdkconfig.h"
#include "sevenchord_pins.h"

#if !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT
#include "esp_adc/adc_oneshot.h"
#endif

static const char *TAG = "sc_strum";

#if !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT

_Static_assert(CONFIG_FREERTOS_HZ >= 1000, "the 1 kHz strum sampling needs CONFIG_FREERTOS_HZ=1000");

#define DIAG_PERIOD_SAMPLES 200
#define X_PERIOD_SAMPLES 5 /* both axes are sampled every 5 ms to choose the direction */
#define ERROR_LOG_MASK 0x3F

static adc_oneshot_unit_handle_t s_adc;
#ifdef CONFIG_SEVENCHORD_XSEL_INVERT /* a bool option that is off is not defined at all */
#define XSEL_INVERT true
#else
#define XSEL_INVERT false
#endif
#ifdef CONFIG_SEVENCHORD_YSEL_INVERT
#define YSEL_INVERT true
#else
#define YSEL_INVERT false
#endif

static adc_channel_t s_chan_y;
static adc_channel_t s_chan_x;
static bool s_xsel_enabled; /* false if the X axis cannot be read: left / right then do nothing */
static sc_xsel_config_t s_xcfg;
static sc_xsel_config_t s_ycfg;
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

    sc_xsel_t xsel;
    sc_xsel_t ysel;
    if (s_xsel_enabled && (sc_xsel_init(&xsel, &s_xcfg) != SC_OK || sc_xsel_init(&ysel, &s_ycfg) != SC_OK)) {
        s_xsel_enabled = false; /* validated in start(); defensive */
    }
    sc_dir_t dir = SC_DIR_CENTER;
    sc_dir_t sent_dir = SC_DIR_CENTER; /* last direction delivered to the engine */
    unsigned x_div = 0;
    int last_x = -1;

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
                ESP_LOGW(TAG, "ADC read failed (%s), %u error(s) so far", esp_err_to_name(err), (unsigned)read_errors);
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
            const gesture_event_t g = {.type = SC_GESTURE_STRUM,
                                       .string = events[i].string,
                                       .velocity = events[i].velocity,
                                       .ms = now,
                                       .t_us = sample_us};
            if (xQueueSend(g_q_gesture, &g, 0) != pdTRUE) {
                dropped++;
                if ((dropped & ERROR_LOG_MASK) == 1) {
                    ESP_LOGW(TAG, "gesture queue full, %u gesture(s) dropped", (unsigned)dropped);
                }
            }
        }

        if (s_xsel_enabled && ++x_div >= X_PERIOD_SAMPLES) {
            x_div = 0;
            int rx = 0;
            if (adc_oneshot_read(s_adc, s_chan_x, &rx) == ESP_OK) {
                last_x = rx;
                int8_t sel;
                (void)sc_xsel_update(&xsel, (uint16_t)(rx < 0 ? 0 : rx), &sel);
                (void)sc_xsel_update(&ysel, (uint16_t)raw, &sel);
                dir = sc_dir_combine(dir, sc_xsel_state(&xsel), sc_xsel_state(&ysel));
            }
            /* The direction is a state, not an event: if the queue was full, retry on the next read
             * instead of leaving the engine with a stale value. */
            if (dir != sent_dir) {
                const gesture_event_t g = {.type = SC_GESTURE_DIR, .dir = (int8_t)dir, .ms = now, .t_us = 0};
                if (xQueueSend(g_q_gesture, &g, 0) == pdTRUE) {
                    sent_dir = dir;
                }
            }
        }

#if CONFIG_SEVENCHORD_DIAG_INPUT_LOG
        if (++diag_count >= DIAG_PERIOD_SAMPLES) {
            diag_count = 0;
            ESP_LOGI(TAG, "diag y_raw=%d y_filtered=%u x_raw=%d adc_errors=%u dir=%d", raw,
                     (unsigned)sc_strum_filtered(&st), last_x, (unsigned)read_errors, (int)sent_dir);
        }
#else
        (void)diag_count;
        (void)last_x;
#endif
    }
}

esp_err_t sc_strum_task_start(void)
{
    s_cfg = calibration_from_kconfig();
    if (sc_strum_config_validate(&s_cfg) != SC_OK) {
        ESP_LOGE(TAG,
                 "invalid strum calibration (center=%u dead_zone=%u hysteresis=%u): the hysteresis must "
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
    /* X axis: optional. A failure here costs the accidental selection, not the strum. */
    s_xcfg = (sc_xsel_config_t){
        .center = CONFIG_SEVENCHORD_XSEL_CENTER,
        .threshold = CONFIG_SEVENCHORD_XSEL_THRESHOLD,
        .hysteresis = CONFIG_SEVENCHORD_XSEL_HYSTERESIS,
        .confirm = CONFIG_SEVENCHORD_XSEL_CONFIRM,
        .invert = XSEL_INVERT,
    };
    s_ycfg = (sc_xsel_config_t){
        .center = CONFIG_SEVENCHORD_STRUM_CENTER,
        .threshold = CONFIG_SEVENCHORD_YSEL_THRESHOLD,
        .hysteresis = CONFIG_SEVENCHORD_YSEL_HYSTERESIS,
        .confirm = CONFIG_SEVENCHORD_XSEL_CONFIRM,
        .invert = YSEL_INVERT,
    };
    adc_unit_t unit_x = ADC_UNIT_1;
    s_xsel_enabled = false;
    if (sc_xsel_config_validate(&s_xcfg) != SC_OK || sc_xsel_config_validate(&s_ycfg) != SC_OK) {
        ESP_LOGW(TAG,
                 "invalid direction calibration (X center=%u threshold=%u, Y center=%u threshold=%u): "
                 "no direction selection",
                 (unsigned)s_xcfg.center, (unsigned)s_xcfg.threshold, (unsigned)s_ycfg.center,
                 (unsigned)s_ycfg.threshold);
    } else if (adc_oneshot_io_to_channel(SC_PIN_JOY_X, &unit_x, &s_chan_x) != ESP_OK || unit_x != ADC_UNIT_1 ||
               adc_oneshot_config_channel(s_adc, s_chan_x, &chan_cfg) != ESP_OK) {
        ESP_LOGW(TAG, "cannot read the joystick X axis on GPIO %d: no direction selection", SC_PIN_JOY_X);
    } else {
        s_xsel_enabled = true;
    }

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
