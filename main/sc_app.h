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
#include "freertos/task.h"

#include "sc_dir.h"
#include "sc_jingle.h"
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
#define SC_EVT_MIDI_LINK (1u << 4) /* state: a host can receive MIDI (connected and notifications on) */
/* State: position of the mode, 0..2 (BUTTON, NOTE, STRUM); the feedback task beeps position + 1 times. */
#define SC_EVT_MODE_POS0 (1u << 5)
#define SC_EVT_MODE_POS1 (1u << 6)
/* One-shot: a volume button was pressed (chirp reflects level, double-beep signals min/max). */
#define SC_EVT_VOL_UP (1u << 7)
#define SC_EVT_VOL_DOWN (1u << 8)
#define SC_EVT_VOL_LIMIT_MIN (1u << 9)
#define SC_EVT_VOL_LIMIT_MAX (1u << 10)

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
    uint32_t t_us; /**< See gesture_event_t. */
} button_event_t;

typedef enum {
    SC_GESTURE_STRUM = 0, /**< One string of the current chord. */
    SC_GESTURE_HIT,       /**< The whole chord, strummed quickly. */
    SC_GESTURE_DIR        /**< Joystick direction changed (sc_dir_t in `dir`). */
} sc_gesture_type_t;

typedef struct {
    sc_gesture_type_t type;
    uint8_t string;   /**< STRUM only. */
    int8_t dir;       /**< DIR only: an sc_dir_t. */
    uint8_t velocity; /**< 1..127. */
    uint32_t ms;
    uint32_t t_us; /**< Creation time (esp_timer, low 32 bits) for the internal latency measurement; 0 = unknown. */
} gesture_event_t;

extern QueueHandle_t g_q_button;
extern QueueHandle_t g_q_gesture;
extern QueueHandle_t g_q_link;
extern QueueHandle_t g_q_jingle;
extern EventGroupHandle_t g_sc_events;

/** Create the queues and the event group. Call once, before any task. */
esp_err_t sc_app_init(void);

/** Monotonic milliseconds since boot (wraps after ~49 days; all users are wrap-safe). */
uint32_t sc_now_ms(void);

/** Monotonic microseconds since boot, low 32 bits (wraps after ~71 min; differences stay valid). */
uint32_t sc_now_us(void);

/** Register a task so the diagnostic report can show its free stack. Safe to call with NULL. */
void sc_app_register_task(TaskHandle_t task, const char *name);

/** Log the free stack (high-water mark) of every registered task. */
void sc_app_log_stacks(void);

/** Record the BLE connection state and notify the feedback task. */
void sc_app_set_connected(bool connected);

/**
 * Tell the engine whether the MIDI link is usable (host connected AND notifications on).
 * Safe from any task; the engine applies it in order with the other events.
 */
void sc_app_post_midi_link(bool up);

/** Queue a validated jingle command from the live view (newest wins, never blocks). */
void sc_app_post_jingle_cmd(const sc_jingle_cmd_t *cmd);

/** Share the current MIDI volume (0..127) with the feedback task for proportional volume beeps. */
void sc_app_set_volume_level(uint8_t volume);
uint8_t sc_app_get_volume_level(void);

#ifdef __cplusplus
}
#endif

#endif /* SC_APP_H */
