#include "sc_engine_task.h"

#include <stdbool.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"
#include "sc_debug.h"
#include "sc_engine.h"
#include "sc_jingle.h"
#include "sc_midi_tx.h"
#include "sdkconfig.h"
#if CONFIG_SEVENCHORD_LIVE_VIEW
#include "sc_live_view.h"
#endif

static const char *TAG = "sc_engine";

#define TICK_MS 10 /* longest sleep: bounds the latency of note timeouts */

static QueueSetHandle_t s_set;
static TaskHandle_t s_engine_task;
static sc_engine_t s_engine;

/* Only the engine task reads or modifies jingle playback. Any key, click, strum or link change
 * stops the jingle and emits Note Off for every active slot first so no note can stay stuck. */
static bool s_jingle_playing;
static bool s_jingle_repeat;
static unsigned s_jingle_song;
static uint32_t s_jingle_start_ms;
static uint32_t s_jingle_step_id;
static int s_jingle_notes[SC_CHORD_STRING_COUNT] = {-1, -1, -1, -1, -1, -1};
#if CONFIG_SEVENCHORD_LIVE_VIEW
static sc_jingle_frame_t s_jingle_frame;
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

static void jingle_all_off(uint32_t t_us)
{
    sc_engine_out_t out = {0};
    for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        if (s_jingle_notes[i] >= 0) {
            out.msgs[out.count++] = sc_midi_note_off(s_engine.cfg.channel, (uint8_t)s_jingle_notes[i]);
            s_jingle_notes[i] = -1;
        }
    }
    if (out.count > 0) {
        forward(&out, t_us);
    }
}

static void jingle_apply_frame(const sc_jingle_frame_t *frame, uint32_t t_us)
{
    sc_engine_out_t out = {0};
    const bool new_step = (frame->step_id != s_jingle_step_id);
    if (new_step) {
        for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
            if (s_jingle_notes[i] >= 0) {
                out.msgs[out.count++] = sc_midi_note_off(s_engine.cfg.channel, (uint8_t)s_jingle_notes[i]);
                s_jingle_notes[i] = -1;
            }
        }
        s_jingle_step_id = frame->step_id;
    }
    for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        const int target = frame->string_active[i] ? (int)frame->notes[i] : -1;
        if (target == s_jingle_notes[i]) {
            continue;
        }
        if (s_jingle_notes[i] >= 0) {
            out.msgs[out.count++] = sc_midi_note_off(s_engine.cfg.channel, (uint8_t)s_jingle_notes[i]);
            s_jingle_notes[i] = -1;
        }
        if (target >= 0) {
            const uint8_t vel = (frame->velocities[i] > 0u) ? frame->velocities[i] : s_engine.cfg.button_velocity;
            out.msgs[out.count++] = sc_midi_note_on(s_engine.cfg.channel, (uint8_t)target, vel);
            s_jingle_notes[i] = target;
        }
    }
    if (out.count > 0) {
        forward(&out, t_us);
    }
}

static void jingle_stop(uint32_t t_us)
{
    jingle_all_off(t_us);
    s_jingle_playing = false;
    s_jingle_step_id = 0u;
}

static void jingle_step(uint32_t now, uint32_t t_us)
{
    if (!s_jingle_playing) {
        return;
    }
    sc_jingle_frame_t frame;
    if (!sc_jingle_eval(s_jingle_song, (uint32_t)(now - s_jingle_start_ms), &frame)) {
        if (!s_jingle_repeat) {
            jingle_stop(t_us);
            return;
        }
        jingle_all_off(t_us);
        s_jingle_step_id = 0u;
        s_jingle_start_ms = now;
        if (!sc_jingle_eval(s_jingle_song, 0u, &frame)) {
            jingle_stop(t_us);
            return;
        }
    }
#if CONFIG_SEVENCHORD_LIVE_VIEW
    s_jingle_frame = frame;
#endif
    jingle_apply_frame(&frame, t_us);
}

static void jingle_start(unsigned song, uint32_t now, uint32_t t_us)
{
    if (song >= SC_JINGLE_COUNT) {
        return;
    }
    jingle_stop(t_us);
    sc_engine_out_t out;
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        if (sc_engine_key(&s_engine, (sc_chord_t)c, false, now, &out) > 0) {
            forward(&out, t_us);
        }
    }
    s_jingle_song = song;
    s_jingle_start_ms = now;
    s_jingle_step_id = 0u;
    s_jingle_playing = true;
    ESP_LOGI(TAG, "jingle %u (%s) start (repeat=%u)", song + 1u, sc_jingle_name(song), (unsigned)s_jingle_repeat);
    jingle_step(now, t_us);
}

static void handle_jingle_cmd(const sc_jingle_cmd_t *cmd, uint32_t now)
{
    switch (cmd->type) {
    case SC_JINGLE_CMD_PLAY:
        s_jingle_repeat = cmd->repeat;
        jingle_start(cmd->song, now, 0);
        break;
    case SC_JINGLE_CMD_STOP:
        s_jingle_repeat = cmd->repeat;
        jingle_stop(0);
        break;
    case SC_JINGLE_CMD_SET_REPEAT: s_jingle_repeat = cmd->repeat; break;
    default: break;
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

/* No message means the volume is at its limit: signal whether it hit minimum or maximum. */
static void announce_volume(bool changed, EventBits_t direction, EventBits_t limit_bit)
{
    xEventGroupSetBits(g_sc_events, changed ? direction : limit_bit);
}

/* Joystick button: acts on the release, so the duration of the press tells short, long and jingle apart. */
static void handle_joy_button(const button_event_t *b, uint32_t now)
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
    const uint32_t held_ms = (uint32_t)(b->ms - s_down_ms);
    if (held_ms >= (uint32_t)CONFIG_SEVENCHORD_JOY_JINGLE_HOLD_MS) {
        jingle_start(sc_jingle_song_for_mode(s_engine.mode), now, b->t_us);
        return;
    }
    jingle_stop(b->t_us);
    sc_engine_out_t out;
    const bool long_press = held_ms >= (uint32_t)CONFIG_SEVENCHORD_JOY_LONG_PRESS_MS;
    sc_engine_joy_click(&s_engine, long_press, &out);
    forward(&out, b->t_us);
    announce_mode();
}

static void handle_button(const button_event_t *b, uint32_t now)
{
    sc_engine_out_t out;
    if (b->id <= SC_BTN_KEY_LAST) {
        if (b->pressed) {
            jingle_stop(b->t_us);
        }
        sc_engine_key(&s_engine, (sc_chord_t)b->id, b->pressed, now, &out);
        forward(&out, b->t_us);
        return;
    }
    if (b->id == SC_BTN_MODE) {
        handle_joy_button(b, now);
        return;
    }
    if (!b->pressed) { /* the volume buttons act on the press only */
        return;
    }
    switch (b->id) {
    case SC_BTN_VOL_DOWN:
        sc_engine_volume(&s_engine, -1, &out);
        forward(&out, b->t_us);
        sc_app_set_volume_level(s_engine.volume);
        announce_volume(out.count > 0, SC_EVT_VOL_DOWN, SC_EVT_VOL_LIMIT_MIN);
        break;
    case SC_BTN_VOL_UP:
        sc_engine_volume(&s_engine, +1, &out);
        forward(&out, b->t_us);
        sc_app_set_volume_level(s_engine.volume);
        announce_volume(out.count > 0, SC_EVT_VOL_UP, SC_EVT_VOL_LIMIT_MAX);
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
    jingle_stop(g->t_us);
    if (g->type == SC_GESTURE_STRUM) {
        sc_engine_strum(&s_engine, g->string, g->velocity, now, &out);
        forward(&out, g->t_us);
        return;
    }
    /* Hit: play the whole selected chord quickly, low string first. */
    for (uint8_t s = 0; s < SC_CHORD_STRING_COUNT; s++) {
        sc_engine_strum(&s_engine, s, g->velocity, now, &out);
        forward(&out, g->t_us);
    }
}

static void handle_link(bool up)
{
    sc_engine_out_t out;
    sc_midi_tx_set_link(up);
    jingle_stop(0);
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
        } else if (member == g_q_jingle) {
            sc_jingle_cmd_t cmd;
            if (xQueueReceive(g_q_jingle, &cmd, 0) == pdTRUE) {
                handle_jingle_cmd(&cmd, now);
            }
        }

        sc_engine_out_t out;
        if (sc_engine_tick(&s_engine, now, &out) > 0) {
            forward(&out, 0);
        }
        jingle_step(now, 0);
#if CONFIG_SEVENCHORD_LIVE_VIEW
        const int active_jingle = s_jingle_playing ? (int)s_jingle_song : -1;
        if (s_jingle_playing) {
            sc_engine_t view = s_engine;
            if (s_jingle_frame.style == SC_JINGLE_STYLE_STRUM) {
                view.mode = SC_MODE_STRUM;
            } else if (s_jingle_frame.style == SC_JINGLE_STYLE_CHORD) {
                view.mode = SC_MODE_BUTTON;
            } else {
                view.mode = SC_MODE_NOTE;
            }
            view.chord = s_jingle_frame.chord;
            view.shift = s_jingle_frame.shift;
            view.quality = s_jingle_frame.quality;
            for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
                view.str[i].active = (s_jingle_notes[i] >= 0);
                view.str[i].note = (s_jingle_notes[i] >= 0) ? (uint8_t)s_jingle_notes[i] : 0u;
            }
            sc_live_view_engine(&view, active_jingle, s_jingle_repeat);
        } else {
            sc_live_view_engine(&s_engine, active_jingle, s_jingle_repeat);
        }
#endif
    }
}

esp_err_t sc_engine_task_start(void)
{
    const sc_engine_config_t cfg = {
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
    sc_app_set_volume_level(s_engine.volume);

    s_set = xQueueCreateSet(SC_Q_BUTTON_LEN + SC_Q_GESTURE_LEN + SC_Q_LINK_LEN + SC_Q_JINGLE_LEN);
    if (s_set == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (xQueueAddToSet(g_q_button, s_set) != pdPASS || xQueueAddToSet(g_q_gesture, s_set) != pdPASS ||
        xQueueAddToSet(g_q_link, s_set) != pdPASS || xQueueAddToSet(g_q_jingle, s_set) != pdPASS) {
        ESP_LOGE(TAG, "cannot add the queues to the set (start the engine before the producers)");
        return ESP_FAIL;
    }
    if (xTaskCreate(engine_task, "chord_engine", SC_STACK_ENGINE, NULL, SC_PRIO_ENGINE, &s_engine_task) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    sc_app_register_task(s_engine_task, "chord_engine");
    return ESP_OK;
}
