#include "sc_buttons.h"

#include <stdbool.h>

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"
#include "sc_debounce.h"
#include "sc_debug.h"
#include "sdkconfig.h"
#include "sevenchord_pins.h"

#if !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT
#include "driver/gpio.h"
#endif

static const char *TAG = "sc_buttons";

#if !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT

#define NOTIFY_EDGE (1u << 0)
#define NOTIFY_TICK (1u << 1)
#define SCAN_PERIOD_US 1000
#define IDLE_SCANS_BEFORE_SLEEP 20
#define PUBLISH_TIMEOUT_MS 20

static const int k_pins[SC_BTN_COUNT] = {
    SC_PIN_KEY_C, SC_PIN_KEY_D, SC_PIN_KEY_E,    SC_PIN_KEY_F,  SC_PIN_KEY_G,
    SC_PIN_KEY_A, SC_PIN_KEY_B, SC_PIN_VOL_DOWN, SC_PIN_VOL_UP, SC_PIN_JOY_BUTTON,
};

static sc_debounce_t s_db[SC_BTN_COUNT];
static TaskHandle_t s_task;
static esp_timer_handle_t s_timer;
static uint32_t s_publish_failures;

/* Interrupt: notify the scan task and nothing else (no log, no queue, no ADC/I2C/BLE). */
static void IRAM_ATTR button_isr(void *arg)
{
    (void)arg;
    BaseType_t woken = pdFALSE;
    xTaskNotifyFromISR(s_task, NOTIFY_EDGE, eSetBits, &woken);
    if (woken == pdTRUE) {
        portYIELD_FROM_ISR(woken);
    }
}

/* esp_timer task context (not an ISR): request one scan. */
static void scan_tick(void *arg)
{
    (void)arg;
    xTaskNotify(s_task, NOTIFY_TICK, eSetBits);
}

static void publish(sc_button_id_t id, bool pressed, uint32_t now_ms)
{
    const button_event_t ev = {.id = id, .pressed = pressed, .ms = now_ms, .t_us = sc_now_us()};
    if (pressed) {
        sc_dbg_latency_rise();
    }
#if CONFIG_SEVENCHORD_DIAG_INPUT_LOG
    ESP_LOGI(TAG, "button %d %s", (int)id, pressed ? "pressed" : "released");
#endif
    /* A lost release would leave a BUTTON-mode chord ringing until its safety timeout, so wait a
     * little for room instead of dropping. */
    if (xQueueSend(g_q_button, &ev, pdMS_TO_TICKS(PUBLISH_TIMEOUT_MS)) != pdTRUE) {
        s_publish_failures++;
        if ((s_publish_failures & 0x3F) == 1) {
            ESP_LOGW(TAG, "button queue full, %u event(s) lost", (unsigned)s_publish_failures);
        }
    }
}

static void buttons_task(void *arg)
{
    (void)arg;
    bool scanning = false;
    unsigned idle_scans = 0;

    for (;;) {
        uint32_t bits = 0;
        xTaskNotifyWait(0, UINT32_MAX, &bits, portMAX_DELAY);
        if (!scanning) {
            if (esp_timer_start_periodic(s_timer, SCAN_PERIOD_US) == ESP_OK) {
                scanning = true;
            } else {
                ESP_LOGE(TAG, "cannot start the scan timer");
            }
            idle_scans = 0;
        }

        const uint32_t now = sc_now_ms();
        bool all_idle = true;
        for (int i = 0; i < SC_BTN_COUNT; i++) {
            const bool level_high = gpio_get_level((gpio_num_t)k_pins[i]) != 0;
            if (sc_debounce_update(&s_db[i], level_high)) {
                publish((sc_button_id_t)i, !s_db[i].stable, now); /* low = pressed */
            }
            all_idle = all_idle && sc_debounce_idle(&s_db[i]);
        }
        if (all_idle) {
            if (++idle_scans >= IDLE_SCANS_BEFORE_SLEEP && scanning) {
                (void)esp_timer_stop(s_timer);
                scanning = false;
            }
        } else {
            idle_scans = 0;
        }
    }
}

esp_err_t sc_buttons_start(void)
{
    uint64_t mask = 0;
    for (int i = 0; i < SC_BTN_COUNT; i++) {
        if (!GPIO_IS_VALID_GPIO(k_pins[i]) || (mask & (1ULL << k_pins[i])) != 0) {
            ESP_LOGE(TAG, "button %d: GPIO %d is invalid or used twice", i, k_pins[i]);
            return ESP_ERR_INVALID_ARG;
        }
        mask |= 1ULL << k_pins[i];
    }

    const gpio_config_t cfg = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        return err;
    }

    for (int i = 0; i < SC_BTN_COUNT; i++) {
        sc_debounce_init(&s_db[i], gpio_get_level((gpio_num_t)k_pins[i]) != 0, CONFIG_SEVENCHORD_DEBOUNCE_SAMPLES);
    }

    const esp_timer_create_args_t timer_args = {.callback = scan_tick, .name = "btn_scan"};
    err = esp_timer_create(&timer_args, &s_timer);
    if (err != ESP_OK) {
        return err;
    }
    if (xTaskCreatePinnedToCore(buttons_task, "scan_buttons", SC_STACK_BUTTONS, NULL, SC_PRIO_BUTTONS, &s_task,
                                SC_CORE_SENSORS) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    sc_app_register_task(s_task, "scan_buttons");

    err = gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) { /* INVALID_STATE: already installed */
        return err;
    }
    for (int i = 0; i < SC_BTN_COUNT; i++) {
        err = gpio_isr_handler_add((gpio_num_t)k_pins[i], button_isr, NULL);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

#else /* simulation: the script injects events straight into g_q_button */

esp_err_t sc_buttons_start(void)
{
    ESP_LOGI(TAG, "SIM: no GPIO, button events come from the scripted input");
    return ESP_OK;
}

#endif
