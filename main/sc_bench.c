#include "sc_bench.h"

#include "sdkconfig.h"

#if CONFIG_SEVENCHORD_BENCH_SCRIPT

#include <stdbool.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"

static const char *TAG = "sc_bench";

#define BURST_EVERY_N_CYCLES 5
#define CYCLE_PAUSE_MS 2000

static TaskHandle_t s_task;
static unsigned s_cycle;

static bool link_up(void)
{
    return (xEventGroupGetBits(g_sc_events) & SC_EVT_MIDI_LINK) != 0;
}

static bool wait_ms(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
    return link_up(); /* every step stops early if the host went away */
}

static void key(sc_button_id_t id, bool pressed)
{
    const button_event_t ev = {.id = id, .pressed = pressed, .ms = sc_now_ms(), .t_us = sc_now_us()};
    (void)xQueueSend(g_q_button, &ev, portMAX_DELAY);
}

static void strum(uint8_t string, uint8_t velocity)
{
    const gesture_event_t g = {.type = SC_GESTURE_STRUM, .string = string, .velocity = velocity,
                               .ms = sc_now_ms(), .t_us = sc_now_us()};
    (void)xQueueSend(g_q_gesture, &g, 0);
}

static void click(sc_button_id_t id)
{
    key(id, true);
    vTaskDelay(pdMS_TO_TICKS(20));
    key(id, false);
}

static unsigned mode_position(void)
{
    const EventBits_t b = xEventGroupGetBits(g_sc_events);
    return ((b & SC_EVT_MODE_POS0) != 0 ? 1u : 0u) | ((b & SC_EVT_MODE_POS1) != 0 ? 2u : 0u);
}

static void direction(sc_dir_t dir)
{
    const gesture_event_t g = {.type = SC_GESTURE_DIR, .dir = (int8_t)dir, .ms = sc_now_ms(), .t_us = 0};
    (void)xQueueSend(g_q_gesture, &g, 0);
}

/* Reach a mode with the joystick button (position 0 BUTTON, 1 NOTE, 2 STRUM): a short click goes
 * BUTTON <-> NOTE, a long press goes between STRUM and the others. */
static bool go_to_mode(unsigned position)
{
    for (int i = 0; i < 3 && mode_position() != position; i++) {
        const bool long_press = (position == 2) || (mode_position() == 2);
        key(SC_BTN_MODE, true);
        if (!wait_ms(long_press ? CONFIG_SEVENCHORD_JOY_LONG_PRESS_MS + 100 : 20)) {
            key(SC_BTN_MODE, false);
            return false;
        }
        key(SC_BTN_MODE, false);
        if (!wait_ms(150)) {
            return false;
        }
    }
    return mode_position() == position;
}

static bool play_strum_part(void)
{
    key(SC_BTN_KEY_FIRST + SC_CHORD_C, true);
    if (!wait_ms(30)) {
        return false;
    }
    for (uint8_t s = 0; s < SC_CHORD_STRING_COUNT; s++) { /* down: low to high, getting louder */
        strum(s, (uint8_t)(50 + 12 * s));
        if (!wait_ms(60)) {
            return false;
        }
    }
    for (int s = SC_CHORD_STRING_COUNT - 1; s >= 0; s--) { /* up: high to low, getting softer */
        strum((uint8_t)s, (uint8_t)(110 - 12 * (SC_CHORD_STRING_COUNT - 1 - s)));
        if (!wait_ms(60)) {
            return false;
        }
    }
    key(SC_BTN_KEY_FIRST + SC_CHORD_G, true); /* chord change while strings still ring */
    if (!wait_ms(30)) {
        return false;
    }
    strum(1, 100);
    strum(1, 90); /* re-strike of the same string */
    return wait_ms(900);
}

static bool play_button_part(void)
{
    if (!go_to_mode(0)) { /* BUTTON */
        return false;
    }
    for (int chord = 0; chord < SC_CHORD_COUNT; chord++) {
        key((sc_button_id_t)(SC_BTN_KEY_FIRST + chord), true);
        if (!wait_ms(200)) {
            return false;
        }
        /* The joystick direction changes the variation of the held chord: minor, flat, sharp, natural. */
        static const sc_dir_t k_dirs[] = {SC_DIR_DOWN, SC_DIR_RIGHT, SC_DIR_LEFT, SC_DIR_UP, SC_DIR_CENTER};
        for (size_t d = 0; d < sizeof(k_dirs) / sizeof(k_dirs[0]); d++) {
            direction(k_dirs[d]);
            if (!wait_ms(120)) {
                return false;
            }
        }
        key((sc_button_id_t)(SC_BTN_KEY_FIRST + chord), false);
        if (!wait_ms(150)) {
            return false;
        }
    }
    if (!go_to_mode(1)) { /* NOTE: one dry note */
        return false;
    }
    key(SC_BTN_KEY_FIRST + SC_CHORD_C, true);
    if (!wait_ms(150)) {
        return false;
    }
    direction(SC_DIR_LEFT);
    if (!wait_ms(150)) {
        return false;
    }
    direction(SC_DIR_CENTER);
    key(SC_BTN_KEY_FIRST + SC_CHORD_C, false);
    return wait_ms(150);
}

static bool play_volume_part(void)
{
    for (int i = 0; i < 2; i++) {
        click(SC_BTN_VOL_UP);
        if (!wait_ms(120)) {
            return false;
        }
    }
    for (int i = 0; i < 2; i++) {
        click(SC_BTN_VOL_DOWN);
        if (!wait_ms(120)) {
            return false;
        }
    }
    return true;
}

static bool play_burst(void)
{
    /* Strums and key edges produced much faster than the engine drains them. */
    for (int round = 0; round < 30; round++) {
        for (int i = 0; i < 12; i++) {
            strum((uint8_t)(i % SC_CHORD_STRING_COUNT), (uint8_t)(1 + (i * 11) % 127));
        }
        key((sc_button_id_t)(round % SC_CHORD_COUNT), true);
        key((sc_button_id_t)((round + 3) % SC_CHORD_COUNT), true);
        if (!wait_ms(6)) {
            return false;
        }
        key((sc_button_id_t)(round % SC_CHORD_COUNT), false);
        key((sc_button_id_t)((round + 3) % SC_CHORD_COUNT), false);
        if (!wait_ms(4)) {
            return false;
        }
    }
    return true;
}

static void bench_task(void *arg)
{
    (void)arg;
    for (;;) {
        (void)xEventGroupWaitBits(g_sc_events, SC_EVT_MIDI_LINK, pdFALSE, pdFALSE, portMAX_DELAY);
        s_cycle++;
        ESP_LOGI(TAG, "cycle %u start (link up)", s_cycle);

        (void)go_to_mode(2); /* STRUM: a previous cycle may have been cut short in another mode */
        bool ok = play_strum_part() && play_button_part() && play_volume_part();
        ok = go_to_mode(2) && ok; /* back to STRUM */
        if (ok && (s_cycle % BURST_EVERY_N_CYCLES) == 0) {
            ESP_LOGI(TAG, "cycle %u burst", s_cycle);
            ok = play_burst();
            vTaskDelay(pdMS_TO_TICKS(1500));
        }
        ESP_LOGI(TAG, "cycle %u %s", s_cycle, ok ? "done" : "cut short (link lost)");
        vTaskDelay(pdMS_TO_TICKS(CYCLE_PAUSE_MS));
    }
}

esp_err_t sc_bench_start(void)
{
    ESP_LOGW(TAG, "BENCH SCRIPT ACTIVE: GPIO and ADC inputs are not read; events are injected");
    if (xTaskCreate(bench_task, "bench", SC_STACK_SIM, NULL, SC_PRIO_BUTTONS, &s_task) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    sc_app_register_task(s_task, "bench");
    return ESP_OK;
}

#else

esp_err_t sc_bench_start(void)
{
    return ESP_OK;
}

#endif
