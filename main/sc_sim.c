#include "sc_sim.h"

#include "sdkconfig.h"

#if CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT

#include <stdbool.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"

static const char *TAG = "sim";

static void wait_ms(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static void key(sc_button_id_t id, bool pressed)
{
    const button_event_t ev = {.id = id, .pressed = pressed, .ms = sc_now_ms(), .t_us = sc_now_us()};
    (void)xQueueSend(g_q_button, &ev, portMAX_DELAY);
}

static void click(sc_button_id_t id)
{
    key(id, true);
    wait_ms(20);
    key(id, false);
}

static void strum(uint8_t string, uint8_t velocity)
{
    const gesture_event_t g = {
        .type = SC_GESTURE_STRUM, .string = string, .velocity = velocity, .ms = sc_now_ms(), .t_us = sc_now_us()};
    (void)xQueueSend(g_q_gesture, &g, 0);
}

static void hit(uint8_t velocity)
{
    const gesture_event_t g = {
        .type = SC_GESTURE_HIT, .string = 0, .velocity = velocity, .ms = sc_now_ms(), .t_us = sc_now_us()};
    (void)xQueueSend(g_q_gesture, &g, 0);
}

static void direction(sc_dir_t dir)
{
    const gesture_event_t g = {.type = SC_GESTURE_DIR, .dir = (int8_t)dir, .ms = sc_now_ms(), .t_us = 0};
    (void)xQueueSend(g_q_gesture, &g, 0);
}

/* Press and hold the joystick button past the long-press threshold, then release. */
static void long_click(sc_button_id_t id)
{
    key(id, true);
    wait_ms(CONFIG_SEVENCHORD_JOY_LONG_PRESS_MS + 100);
    key(id, false);
}

static void link(bool up)
{
    sc_app_set_connected(up);
    sc_app_post_midi_link(up);
}

static void sim_task(void *arg)
{
    (void)arg;
    wait_ms(500);

    ESP_LOGI(TAG, "step 1: link up (expect CC123, Program Change, CC7=100)");
    link(true);
    wait_ms(300);

    ESP_LOGI(TAG, "step 1b: the engine starts in BUTTON mode; a long press of the joystick button -> STRUM");
    long_click(SC_BTN_MODE);
    wait_ms(100);

    ESP_LOGI(TAG, "step 2: STRUM mode, chord C, strum down the six strings");
    key(SC_BTN_KEY_FIRST + SC_CHORD_C, true);
    wait_ms(20);
    for (uint8_t s = 0; s < SC_CHORD_STRING_COUNT; s++) {
        strum(s, (uint8_t)(60 + 12 * s));
        wait_ms(25);
    }
    key(SC_BTN_KEY_FIRST + SC_CHORD_C, false);
    wait_ms(100);

    ESP_LOGI(TAG, "step 3: chord change D while strings still ring (expect Note Off of C), strum, let it time out");
    key(SC_BTN_KEY_FIRST + SC_CHORD_D, true);
    wait_ms(20);
    strum(2, 120);
    strum(2, 100); /* re-strike of the same string: Note Off, Note On */
    wait_ms(1000);

    ESP_LOGI(TAG, "step 4: volume (expect CC7 108 116 124 127 then nothing), then down");
    for (int i = 0; i < 5; i++) {
        click(SC_BTN_VOL_UP);
        wait_ms(30);
    }
    click(SC_BTN_VOL_DOWN);
    wait_ms(100);

    ESP_LOGI(TAG, "step 5a: STRUM mode, chord C, strum with the X axis left (sharp) then right (flat)");
    key(SC_BTN_KEY_FIRST + SC_CHORD_C, true);
    wait_ms(20);
    strum(0, 100);
    direction(SC_DIR_LEFT);
    wait_ms(20);
    strum(1, 100);
    direction(SC_DIR_RIGHT);
    wait_ms(20);
    strum(2, 100);
    direction(SC_DIR_CENTER);
    wait_ms(20);
    key(SC_BTN_KEY_FIRST + SC_CHORD_C, false);
    wait_ms(CONFIG_SEVENCHORD_STRUM_SUSTAIN_MS + 200);

    ESP_LOGI(TAG, "step 5b: long press -> BUTTON, chord C held while the stick goes down, right, left, up, centre");
    long_click(SC_BTN_MODE);
    wait_ms(100);
    key(SC_BTN_KEY_FIRST + SC_CHORD_C, true);
    wait_ms(100);
    direction(SC_DIR_DOWN); /* minor */
    wait_ms(100);
    direction(SC_DIR_RIGHT); /* flat */
    wait_ms(100);
    direction(SC_DIR_LEFT); /* sharp */
    wait_ms(100);
    direction(SC_DIR_UP); /* natural */
    wait_ms(100);
    direction(SC_DIR_CENTER);
    wait_ms(50);
    key(SC_BTN_KEY_FIRST + SC_CHORD_C, false);
    wait_ms(100);

    ESP_LOGI(TAG, "step 5c: short click -> NOTE, one dry note per key, with an accidental changing while held");
    click(SC_BTN_MODE);
    wait_ms(100);
    key(SC_BTN_KEY_FIRST + SC_CHORD_D, true);
    wait_ms(100);
    direction(SC_DIR_LEFT); /* the held note moves up a semitone */
    wait_ms(50);
    key(SC_BTN_KEY_FIRST + SC_CHORD_E, true); /* replaces D */
    wait_ms(100);
    key(SC_BTN_KEY_FIRST + SC_CHORD_D, false);
    key(SC_BTN_KEY_FIRST + SC_CHORD_E, false);
    direction(SC_DIR_CENTER);
    wait_ms(100);

    ESP_LOGI(TAG, "step 5d: short click -> BUTTON, chord E held, chord F pressed while E is held, both released");
    click(SC_BTN_MODE);
    wait_ms(100);
    key(SC_BTN_KEY_FIRST + SC_CHORD_E, true);
    wait_ms(150);
    key(SC_BTN_KEY_FIRST + SC_CHORD_F, true);
    wait_ms(150);
    key(SC_BTN_KEY_FIRST + SC_CHORD_F, false);
    key(SC_BTN_KEY_FIRST + SC_CHORD_E, false);
    wait_ms(150);

    ESP_LOGI(TAG, "step 6: chord G held past the safety timeout (expect three Note Off by timeout)");
    key(SC_BTN_KEY_FIRST + SC_CHORD_G, true);
    wait_ms(CONFIG_SEVENCHORD_NOTE_TIMEOUT_MS + 300);
    key(SC_BTN_KEY_FIRST + SC_CHORD_G, false);
    wait_ms(100);

    ESP_LOGI(TAG, "step 7: link lost while chord A rings (expect Note Off), then back (expect CC123, PC, CC7)");
    key(SC_BTN_KEY_FIRST + SC_CHORD_A, true);
    wait_ms(150);
    link(false);
    wait_ms(150);
    key(SC_BTN_KEY_FIRST + SC_CHORD_A, false);
    link(true);
    wait_ms(300);

    ESP_LOGI(TAG, "step 8: back to STRUM mode (long press), Hit plays the selected chord");
    long_click(SC_BTN_MODE);
    wait_ms(100);
    key(SC_BTN_KEY_FIRST + SC_CHORD_B, true);
    wait_ms(20);
    hit(110);
    wait_ms(CONFIG_SEVENCHORD_STRUM_SUSTAIN_MS + 300);

    ESP_LOGI(TAG, "step 9: stress, bursts of strums and key edges faster than the engine can drain them");
    for (int round = 0; round < 40; round++) {
        for (int i = 0; i < 12; i++) {
            strum((uint8_t)(i % SC_CHORD_STRING_COUNT), (uint8_t)(1 + (i * 11) % 127));
        }
        key((sc_button_id_t)(round % SC_CHORD_COUNT), true);
        key((sc_button_id_t)((round + 3) % SC_CHORD_COUNT), true);
        wait_ms(5);
        key((sc_button_id_t)(round % SC_CHORD_COUNT), false);
        key((sc_button_id_t)((round + 3) % SC_CHORD_COUNT), false);
        if (round == 20) {
            link(false); /* a drop in the middle of the storm */
            wait_ms(20);
            link(true);
        }
        wait_ms(3);
    }
    wait_ms(CONFIG_SEVENCHORD_NOTE_TIMEOUT_MS + 500);

    ESP_LOGI(TAG, "step 10: final link drop, everything must be silent");
    link(false);
    wait_ms(500);
    ESP_LOGI(TAG, "SIM: script complete");
    vTaskDelete(NULL);
}

esp_err_t sc_sim_start(void)
{
    if (xTaskCreate(sim_task, "sim_input", SC_STACK_SIM, NULL, SC_PRIO_BUTTONS, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

#else

esp_err_t sc_sim_start(void)
{
    return ESP_OK;
}

#endif
