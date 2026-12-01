#include "sc_engine_task.h"

#include <stdbool.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"
#include "sc_debug.h"
#include "sc_engine.h"
#include "sc_midi_tx.h"
#include "sdkconfig.h"
#if CONFIG_SEVENCHORD_SPEAKER_TONE
#include "sc_speaker.h"
#include "sc_jingle.h"
#endif
#if CONFIG_SEVENCHORD_LIVE_VIEW
#include "sc_live_view.h"
#endif

static const char *TAG = "sc_engine";

#define TICK_MS 10 /* longest sleep: bounds the latency of note timeouts */

static QueueSetHandle_t s_set;
static TaskHandle_t s_engine_task;
static sc_engine_t s_engine;

#if CONFIG_SEVENCHORD_SPEAKER_TONE
/* Only the engine task reads or changes playback. A normal key preempts the score. */
static bool s_playing;
static unsigned s_song, s_next_song;
static uint32_t s_song_start;

static const sc_engine_t *local_output(uint32_t now)
{
    if (s_playing) {
        unsigned octave;
        int key = sc_jingle_key_at(s_song, now - s_song_start, &octave);
        if (key != SC_JINGLE_DONE) {
            static sc_engine_t melody = {.mode = SC_MODE_NOTE};
            melody.volume = s_engine.volume;
            melody.chord = (int8_t)key;
            melody.str[0].active = key >= 0;
            if (key >= 0) {
                sc_chord_root_note((sc_chord_t)key, &melody.str[0].note);
                melody.str[0].note += (uint8_t)(12u * octave);
            }
            return &melody;
        }
        s_playing = false;
    }
    return &s_engine;
}
#endif

static void forward(const sc_engine_out_t *out, uint32_t t_us)
{
    if (out->count > 0 && t_us != 0) {
        sc_midi_tx_mark_input(t_us); /* start of the internal latency measurement */
    }
    for (size_t i = 0; i < out->count; i++) {
        sc_midi_tx_submit(&out->msgs[i]);
    }
    if (out->count == 0) {
        sc_dbg_latency_fall(); /* nothing will reach the transport for this event */
    }
}

static void announce_mode(void)
{
    const int pos = sc_engine_mode_position(&s_engine); /* 0..3: the feedback task beeps pos + 1 times */
    EventBits_t set = SC_EVT_MODE_CHANGED;
    EventBits_t clear = SC_EVT_MODE_BUTTON | SC_EVT_MODE_POS0 | SC_EVT_MODE_POS1;
    if (s_engine.mode == SC_MODE_BUTTON) {
        set |= SC_EVT_MODE_BUTTON;
    }
    if ((pos & 1) != 0) {
        set |= SC_EVT_MODE_POS0;
    }
    if ((pos & 2) != 0) {
        set |= SC_EVT_MODE_POS1;
    }
    clear &= ~set;
    xEventGroupClearBits(g_sc_events, clear);
    xEventGroupSetBits(g_sc_events, set);
}

/* No message means the volume is at its limit: the feedback task beeps differently. */
static void announce_volume(bool changed, EventBits_t direction)
{
    xEventGroupSetBits(g_sc_events, changed ? direction : SC_EVT_VOL_LIMIT);
}

/* Joystick button: acts on the release, so the duration of the press tells short from long. */
static void handle_joy_button(const button_event_t *b)
{
    static bool s_down;
    static uint32_t s_down_ms;
    if (b->pressed) {
        s_down = true;
        s_down_ms = b->ms;
        return;
    }
    if (!s_down) {
        return; /* a release without a press (the press was lost in a full queue) */
    }
    s_down = false;
    sc_engine_out_t out;
#if CONFIG_SEVENCHORD_SPEAKER_TONE
    if (b->ms - s_down_ms >= 3000u) {
        s_song = s_next_song;
        s_next_song = (s_next_song + 1u) % SC_JINGLE_COUNT;
        s_song_start = b->ms;
        s_playing = true;
        return;
    }
    s_playing = false;
#endif
    const bool long_press = (uint32_t)(b->ms - s_down_ms) >= (uint32_t)CONFIG_SEVENCHORD_JOY_LONG_PRESS_MS;
    sc_engine_joy_click(&s_engine, long_press, &out);
    forward(&out, b->t_us);
    announce_mode();
}

static void handle_button(const button_event_t *b, uint32_t now)
{
    sc_engine_out_t out;
    if (b->id <= SC_BTN_KEY_LAST) {
#if CONFIG_SEVENCHORD_SPEAKER_TONE
        if (b->pressed)
            s_playing = false;
#endif
        sc_engine_key(&s_engine, (sc_chord_t)b->id, b->pressed, now, &out);
        forward(&out, b->t_us);
        return;
    }
    if (b->id == SC_BTN_MODE) {
        handle_joy_button(b);
        return;
    }
    if (!b->pressed) { /* the volume buttons act on the press only */
        return;
    }
    switch (b->id) {
    case SC_BTN_VOL_DOWN:
        sc_engine_volume(&s_engine, -1, &out);
        forward(&out, b->t_us);
        announce_volume(out.count > 0, SC_EVT_VOL_DOWN);
        break;
    case SC_BTN_VOL_UP:
        sc_engine_volume(&s_engine, +1, &out);
        forward(&out, b->t_us);
        announce_volume(out.count > 0, SC_EVT_VOL_UP);
        break;
    default: break;
    }
}

static void handle_gesture(const gesture_event_t *g, uint32_t now)
{
    sc_engine_out_t out;
    if (g->type == SC_GESTURE_DIR) { /* joystick direction: the variation of the held chord */
        sc_engine_direction(&s_engine, (sc_dir_t)g->dir, now, &out);
        forward(&out, g->t_us);
        return;
    }
    if (g->type == SC_GESTURE_STRUM) {
        sc_engine_strum(&s_engine, g->string, g->velocity, now, &out);
        forward(&out, g->t_us);
        return;
    }
    /* Hit: play the whole selected chord quickly, low string first. */
    for (uint8_t s = 0; s < (s_engine.cfg.triad_voicing ? SC_CHORD_TRIAD_SIZE : SC_CHORD_STRING_COUNT); s++) {
        sc_engine_strum(&s_engine, s, g->velocity, now, &out);
        forward(&out, g->t_us);
    }
}

static void handle_link(bool up)
{
    sc_engine_out_t out;
    sc_midi_tx_set_link(up);
    if (up) {
        xEventGroupSetBits(g_sc_events, SC_EVT_MIDI_LINK);
    } else {
        xEventGroupClearBits(g_sc_events, SC_EVT_MIDI_LINK);
    }
    sc_engine_link(&s_engine, up, &out);
    forward(&out, 0);
    ESP_LOGI(TAG, "MIDI link %s", up ? "up" : "down");
}

static void engine_task(void *arg)
{
    (void)arg;
    for (;;) {
        const QueueSetMemberHandle_t member = xQueueSelectFromSet(s_set, pdMS_TO_TICKS(TICK_MS));
        const uint32_t now = sc_now_ms();

        if (member == g_q_link) {
            bool up;
            if (xQueueReceive(g_q_link, &up, 0) == pdTRUE) {
                handle_link(up);
            }
        } else if (member == g_q_button) {
            button_event_t b;
            if (xQueueReceive(g_q_button, &b, 0) == pdTRUE) {
                handle_button(&b, now);
            }
        } else if (member == g_q_gesture) {
            gesture_event_t g;
            if (xQueueReceive(g_q_gesture, &g, 0) == pdTRUE) {
                handle_gesture(&g, now);
            }
        }

        sc_engine_out_t out;
        if (sc_engine_tick(&s_engine, now, &out) > 0) {
            forward(&out, 0);
        }
#if CONFIG_SEVENCHORD_SPEAKER_TONE
        const sc_engine_t *output = local_output(now);
        sc_speaker_update(output);
#elif CONFIG_SEVENCHORD_LIVE_VIEW
        const sc_engine_t *output = &s_engine;
#endif
#if CONFIG_SEVENCHORD_LIVE_VIEW
        sc_live_view_engine(output);
#endif
    }
}

esp_err_t sc_engine_task_start(void)
{
    const sc_engine_config_t cfg = {
#if CONFIG_SEVENCHORD_SPEAKER_TONE
        .triad_voicing = true,
#endif
        .channel = CONFIG_SEVENCHORD_MIDI_CHANNEL,
        .volume_step = CONFIG_SEVENCHORD_VOLUME_STEP,
        .volume_init = CONFIG_SEVENCHORD_VOLUME_INIT,
        .volume_min = CONFIG_SEVENCHORD_VOLUME_MIN,
        .volume_max = CONFIG_SEVENCHORD_VOLUME_MAX,
        .initial_mode = SC_MODE_BUTTON, /* hold a key and push the joystick: the chord appears at once */
        .program = CONFIG_SEVENCHORD_PROGRAM,
        .button_velocity = CONFIG_SEVENCHORD_BUTTON_VELOCITY,
        .note_timeout_ms = CONFIG_SEVENCHORD_NOTE_TIMEOUT_MS,
        .strum_sustain_ms = CONFIG_SEVENCHORD_STRUM_SUSTAIN_MS,
    };
    if (sc_engine_init(&s_engine, &cfg) != SC_OK) {
        ESP_LOGE(TAG, "invalid engine configuration (check the SevenChord > Calibration menu)");
        return ESP_ERR_INVALID_ARG;
    }

    s_set = xQueueCreateSet(SC_Q_BUTTON_LEN + SC_Q_GESTURE_LEN + SC_Q_LINK_LEN);
    if (s_set == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (xQueueAddToSet(g_q_button, s_set) != pdPASS || xQueueAddToSet(g_q_gesture, s_set) != pdPASS ||
        xQueueAddToSet(g_q_link, s_set) != pdPASS) {
        ESP_LOGE(TAG, "cannot add the queues to the set (start the engine before the producers)");
        return ESP_FAIL;
    }
    if (xTaskCreate(engine_task, "chord_engine", SC_STACK_ENGINE, NULL, SC_PRIO_ENGINE, &s_engine_task) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    sc_app_register_task(s_engine_task, "chord_engine");
    return ESP_OK;
}
