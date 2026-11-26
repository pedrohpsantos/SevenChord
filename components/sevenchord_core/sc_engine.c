#include "sc_engine.h"

#include <string.h>

static void out_reset(sc_engine_out_t *out)
{
    out->count = 0;
}

static void out_push(sc_engine_out_t *out, sc_midi_msg_t msg)
{
    /* The caller buffer always has room: see the worst cases in sc_engine.h. */
    if (out->count < SC_ENGINE_MAX_OUT) {
        out->msgs[out->count++] = msg;
    }
}

sc_engine_config_t sc_engine_default_config(void)
{
    const sc_engine_config_t cfg = {
        .channel = 0,
        .volume_step = 8,
        .volume_init = 100,
        .program = 0,
        .button_velocity = 100,
        .note_timeout_ms = 10000,
        .strum_sustain_ms = 800,
    };
    return cfg;
}

static bool config_valid(const sc_engine_config_t *cfg)
{
    return cfg != NULL && cfg->channel <= 15 && cfg->volume_step >= 1 && cfg->volume_step <= 127 &&
           cfg->volume_init <= 127 && cfg->program <= 127 && cfg->button_velocity >= 1 &&
           cfg->button_velocity <= 127 && cfg->note_timeout_ms >= 1 && cfg->strum_sustain_ms >= 1;
}

sc_err_t sc_engine_init(sc_engine_t *e, const sc_engine_config_t *cfg)
{
    if (e == NULL || !config_valid(cfg)) {
        return SC_ERR_INVALID_ARG;
    }
    memset(e, 0, sizeof(*e));
    e->cfg = *cfg;
    e->mode = SC_MODE_STRUM;
    e->chord = -1;
    e->volume = cfg->volume_init;
    return SC_OK;
}

static bool deadline_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

static void all_off(sc_engine_t *e, sc_engine_out_t *out)
{
    for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        if (e->str[i].active) {
            out_push(out, sc_midi_note_off(e->cfg.channel, e->str[i].note));
            e->str[i].active = false;
        }
    }
}

static void note_on(sc_engine_t *e, size_t string, uint8_t note, uint8_t velocity, uint32_t now_ms,
                    uint32_t hold_ms, sc_engine_out_t *out)
{
    if (e->str[string].active) {
        out_push(out, sc_midi_note_off(e->cfg.channel, e->str[string].note));
    }
    out_push(out, sc_midi_note_on(e->cfg.channel, note, velocity));
    e->str[string].active = true;
    e->str[string].note = note;
    e->str[string].deadline_ms = now_ms + hold_ms;
}

size_t sc_engine_key(sc_engine_t *e, sc_chord_t chord, bool pressed, uint32_t now_ms,
                     sc_engine_out_t *out)
{
    if (out == NULL) {
        return 0;
    }
    out_reset(out);
    if (e == NULL || (unsigned)chord >= (unsigned)SC_CHORD_COUNT) {
        return 0;
    }
    e->key_held[chord] = pressed;

    if (e->mode == SC_MODE_BUTTON) {
        if (pressed) {
            uint8_t strings[SC_CHORD_STRING_COUNT];
            if (sc_chord_strings(chord, strings) != SC_OK) {
                return 0;
            }
            all_off(e, out);
            e->chord = (int8_t)chord;
            for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
                note_on(e, i, strings[i], e->cfg.button_velocity, now_ms, e->cfg.note_timeout_ms, out);
            }
        } else if (e->chord == (int8_t)chord) {
            all_off(e, out);
            e->chord = -1;
        }
    } else if (pressed && e->chord != (int8_t)chord) {
        all_off(e, out);
        e->chord = (int8_t)chord;
    }
    return out->count;
}

size_t sc_engine_mode_toggle(sc_engine_t *e, sc_engine_out_t *out)
{
    if (out == NULL) {
        return 0;
    }
    out_reset(out);
    if (e == NULL) {
        return 0;
    }
    all_off(e, out);
    e->mode = (e->mode == SC_MODE_STRUM) ? SC_MODE_BUTTON : SC_MODE_STRUM;
    e->chord = -1;
    memset(e->key_held, 0, sizeof(e->key_held));
    return out->count;
}

size_t sc_engine_volume(sc_engine_t *e, int delta, sc_engine_out_t *out)
{
    if (out == NULL) {
        return 0;
    }
    out_reset(out);
    if (e == NULL || delta == 0) {
        return 0;
    }
    int v = (int)e->volume + (delta > 0 ? (int)e->cfg.volume_step : -(int)e->cfg.volume_step);
    if (v < 0) {
        v = 0;
    }
    if (v > 127) {
        v = 127;
    }
    if (v != (int)e->volume) {
        e->volume = (uint8_t)v;
        out_push(out, sc_midi_cc(e->cfg.channel, SC_MIDI_CC_VOLUME, e->volume));
    }
    return out->count;
}

size_t sc_engine_strum(sc_engine_t *e, uint8_t string, uint8_t velocity, uint32_t now_ms,
                       sc_engine_out_t *out)
{
    if (out == NULL) {
        return 0;
    }
    out_reset(out);
    if (e == NULL || e->mode != SC_MODE_STRUM || e->chord < 0 || string >= SC_CHORD_STRING_COUNT) {
        return 0;
    }
    uint8_t strings[SC_CHORD_STRING_COUNT];
    if (sc_chord_strings((sc_chord_t)e->chord, strings) != SC_OK) {
        return 0;
    }
    if (velocity < 1) {
        velocity = 1;
    }
    if (velocity > 127) {
        velocity = 127;
    }
    note_on(e, string, strings[string], velocity, now_ms, e->cfg.strum_sustain_ms, out);
    return out->count;
}

size_t sc_engine_tick(sc_engine_t *e, uint32_t now_ms, sc_engine_out_t *out)
{
    if (out == NULL) {
        return 0;
    }
    out_reset(out);
    if (e == NULL) {
        return 0;
    }
    for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        if (e->str[i].active && deadline_reached(now_ms, e->str[i].deadline_ms)) {
            out_push(out, sc_midi_note_off(e->cfg.channel, e->str[i].note));
            e->str[i].active = false;
        }
    }
    return out->count;
}

size_t sc_engine_link(sc_engine_t *e, bool up, sc_engine_out_t *out)
{
    if (out == NULL) {
        return 0;
    }
    out_reset(out);
    if (e == NULL) {
        return 0;
    }
    all_off(e, out);
    e->chord = -1;
    memset(e->key_held, 0, sizeof(e->key_held));
    e->link_up = up;
    if (up) {
        out_push(out, sc_midi_cc(e->cfg.channel, SC_MIDI_CC_ALL_NOTES_OFF, 0));
        out_push(out, sc_midi_program(e->cfg.channel, e->cfg.program));
        out_push(out, sc_midi_cc(e->cfg.channel, SC_MIDI_CC_VOLUME, e->volume));
    }
    return out->count;
}

size_t sc_engine_active_notes(const sc_engine_t *e)
{
    size_t n = 0;
    if (e != NULL) {
        for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
            n += e->str[i].active ? 1u : 0u;
        }
    }
    return n;
}
