/*
 * Shared types, queues and the event group that connect the tasks.
 * Ownership: sc_buttons / sc_strum_task / sc_hit produce events, the engine
 * task is the only writer of the musical state, sc_midi_tx is the only user of
 * the MIDI transport and the arpeggiator, sc_buzzer is the only user of LEDC.
 */
#ifndef SC_APP_H
#define SC_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"

#include "sc_strum.h"
#include "sevenchord_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Event-group bits. CONNECTED and MODE_BUTTON are states; the *_CHANGED bits are
 * one-shot notifications consumed by the feedback task. */
#define SC_EVT_BLE_CONNECTED (1u << 0)
#define SC_EVT_MODE_BUTTON (1u << 1)
#define SC_EVT_LINK_CHANGED (1u << 2)
#define SC_EVT_MODE_CHANGED (1u << 3)

/* Buttons 0..6 are the chord keys (C..B), in sc_chord_t order. */
typedef enum {
    SC_BTN_KEY_FIRST = 0,
    SC_BTN_KEY_LAST = SC_CHORD_COUNT - 1,
    SC_BTN_VOL_DOWN = SC_CHORD_COUNT,
    SC_BTN_VOL_UP,
    SC_BTN_MODE,
    SC_BTN_COUNT
} sc_button_id_t;

typedef struct {
    sc_button_id_t id;
    bool pressed;
    uint32_t ms;
} button_event_t;

typedef enum {
    SC_GESTURE_STRUM = 0, /**< One string of the current chord. */
    SC_GESTURE_HIT        /**< The whole chord, strummed quickly. */
} sc_gesture_type_t;

typedef struct {
    sc_gesture_type_t type;
    uint8_t string;   /**< STRUM only. */
    uint8_t velocity; /**< 1..127. */
    uint32_t ms;
} gesture_event_t;

extern QueueHandle_t g_q_button;
extern QueueHandle_t g_q_gesture;
extern QueueHandle_t g_q_link;
extern EventGroupHandle_t g_sc_events;

/** Create the queues and the event group. Call once, before any task. */
esp_err_t sc_app_init(void);

/** Monotonic milliseconds since boot (wraps after ~49 days; all users are wrap-safe). */
uint32_t sc_now_ms(void);

/** Record the BLE connection state and notify the feedback task. */
void sc_app_set_connected(bool connected);

/**
 * Tell the engine whether the MIDI link is usable (host connected AND notifications on).
 * Safe from any task; the engine applies it in order with the other events.
 */
void sc_app_post_midi_link(bool up);

#ifdef __cplusplus
}
#endif

#endif /* SC_APP_H */
