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
        .volume_min = 0,
        .volume_max = 127,
        .program = 0,
        .button_velocity = 100,
        .note_timeout_ms = 10000,
        .strum_sustain_ms = 800,
        .initial_mode = SC_MODE_STRUM,
    };
    return cfg;
}

static bool config_valid(const sc_engine_config_t *cfg)
{
    return cfg != NULL && cfg->channel <= 15 && cfg->volume_step >= 1 && cfg->volume_step <= 127 &&
           cfg->volume_init <= 127 && cfg->volume_max <= 127 && cfg->volume_min <= cfg->volume_max &&
           cfg->program <= 127 && cfg->button_velocity >= 1 && cfg->button_velocity <= 127 &&
           cfg->note_timeout_ms >= 1 && cfg->strum_sustain_ms >= 1 &&
           (unsigned)cfg->initial_mode <= (unsigned)SC_MODE_NOTE;
}

sc_err_t sc_engine_init(sc_engine_t *e, const sc_engine_config_t *cfg)
{
    if (e == NULL || !config_valid(cfg)) {
        return SC_ERR_INVALID_ARG;
    }
    memset(e, 0, sizeof(*e));
    e->cfg = *cfg;
    e->mode = cfg->initial_mode;
    e->chord = -1;
    e->dir = SC_DIR_CENTER;
    e->quality = SC_QUALITY_MAJOR;
    e->shift = 0;
    e->volume = cfg->volume_init;
    if (e->volume < cfg->volume_min) {
        e->volume = cfg->volume_min;
    }
    if (e->volume > cfg->volume_max) {
        e->volume = cfg->volume_max;
    }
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

static void note_on(sc_engine_t *e, size_t string, uint8_t note, uint8_t velocity, uint32_t now_ms, uint32_t hold_ms,
                    sc_engine_out_t *out)
{
    if (e->str[string].active) {
        out_push(out, sc_midi_note_off(e->cfg.channel, e->str[string].note));
    }
    out_push(out, sc_midi_note_on(e->cfg.channel, note, velocity));
    e->str[string].active = true;
    e->str[string].note = note;
    e->str[string].deadline_ms = now_ms + hold_ms;
}

static bool is_direction_mode(sc_mode_t mode)
{
    return mode == SC_MODE_BUTTON || mode == SC_MODE_NOTE;
}

/* The variation a joystick direction asks for in a mode; false when it asks for no change. */
static bool variation_for(sc_mode_t mode, sc_dir_t dir, sc_quality_t *quality, int8_t *shift)
{
    *quality = SC_QUALITY_MAJOR;
    if (mode == SC_MODE_STRUM) { /* the Y axis strums: only the X axis picks an accidental */
        *shift = (int8_t)((dir == SC_DIR_LEFT) ? 1 : (dir == SC_DIR_RIGHT) ? -1 : 0);
        return true;
    }
    switch (dir) {
    case SC_DIR_UP: *shift = 0; return true;
    case SC_DIR_DOWN:
        *quality = SC_QUALITY_MINOR;
        *shift = 0;
        return true;
    case SC_DIR_LEFT: *shift = 1; return true;
    case SC_DIR_RIGHT: *shift = -1; return true;
    default: return false; /* the centre keeps what was chosen */
    }
}

static void set_variation(sc_engine_t *e, sc_quality_t quality, int8_t shift)
{
    e->quality = quality;
    e->shift = shift;
}

/* (Re)sound the held key in a direction mode: the whole chord, or only its root note. */
static void sound_held(sc_engine_t *e, uint32_t now_ms, sc_engine_out_t *out)
{
    uint8_t strings[SC_CHORD_STRING_COUNT];
    if (e->chord < 0 || sc_chord_strings_ex((sc_chord_t)e->chord, e->quality, e->shift, strings) != SC_OK) {
        return;
    }
    all_off(e, out);
    const size_t chord_size = e->cfg.triad_voicing ? SC_CHORD_TRIAD_SIZE : SC_CHORD_STRING_COUNT;
    const size_t n = (e->mode == SC_MODE_NOTE) ? 1u : chord_size;
    for (size_t i = 0; i < n; i++) {
        note_on(e, i, strings[i], e->cfg.button_velocity, now_ms, e->cfg.note_timeout_ms, out);
    }
}

size_t sc_engine_key(sc_engine_t *e, sc_chord_t chord, bool pressed, uint32_t now_ms, sc_engine_out_t *out)
{
    if (out == NULL) {
        return 0;
    }
    out_reset(out);
    if (e == NULL || (unsigned)chord >= (unsigned)SC_CHORD_COUNT) {
        return 0;
    }
    e->key_held[chord] = pressed;

    if (is_direction_mode(e->mode)) {
        if (pressed) {
            /* The stick may already be pushed: that decides the variation of this key press. */
            sc_quality_t q;
            int8_t s;
            if (!variation_for(e->mode, e->dir, &q, &s)) {
                q = SC_QUALITY_MAJOR;
                s = 0;
            }
            set_variation(e, q, s);
            e->chord = (int8_t)chord;
            sound_held(e, now_ms, out);
        } else if (e->chord == (int8_t)chord) {
            all_off(e, out);
            e->chord = -1;
            set_variation(e, SC_QUALITY_MAJOR, 0);
        }
    } else if (pressed && e->chord != (int8_t)chord) {
        all_off(e, out);
        e->chord = (int8_t)chord;
    }
    return out->count;
}

size_t sc_engine_direction(sc_engine_t *e, sc_dir_t dir, uint32_t now_ms, sc_engine_out_t *out)
{
    if (out == NULL) {
        return 0;
    }
    out_reset(out);
    if (e == NULL || !sc_dir_valid(dir)) {
        return 0;
    }
    e->dir = dir;
    sc_quality_t q;
    int8_t s;
    if (!variation_for(e->mode, dir, &q, &s)) {
        return 0;
    }
    const bool quality_changed = (q != e->quality);
    const bool shift_changed = (s != e->shift);
    set_variation(e, q, s);

    if (is_direction_mode(e->mode) && e->chord >= 0 && e->key_held[e->chord]) {
        /* A single dry note has no quality: only an accidental changes it. */
        const bool resound = (e->mode == SC_MODE_NOTE) ? shift_changed : (quality_changed || shift_changed);
        if (resound) {
            sound_held(e, now_ms, out);
        }
    }
    return out->count;
}

static void switch_mode(sc_engine_t *e, sc_mode_t mode, sc_engine_out_t *out)
{
    all_off(e, out);
    e->mode = mode;
    e->chord = -1;
    memset(e->key_held, 0, sizeof(e->key_held));
    sc_quality_t q = SC_QUALITY_MAJOR;
    int8_t s = 0;
    if (mode == SC_MODE_STRUM) {
        (void)variation_for(mode, e->dir, &q, &s); /* the X axis may already be pushed */
    }
    set_variation(e, q, s);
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
    switch_mode(e, (e->mode == SC_MODE_STRUM) ? SC_MODE_BUTTON : SC_MODE_STRUM, out);
    return out->count;
}

size_t sc_engine_joy_click(sc_engine_t *e, bool long_press, sc_engine_out_t *out)
{
    if (out == NULL) {
        return 0;
    }
    out_reset(out);
    if (e == NULL) {
        return 0;
    }
    sc_mode_t next;
    if (long_press) {
        next = (e->mode == SC_MODE_STRUM) ? SC_MODE_BUTTON : SC_MODE_STRUM;
    } else {
        next = (e->mode == SC_MODE_BUTTON) ? SC_MODE_NOTE : SC_MODE_BUTTON;
    }
    switch_mode(e, next, out);
    return out->count;
}

int sc_engine_mode_position(const sc_engine_t *e)
{
    if (e == NULL) {
        return 0;
    }
    switch (e->mode) {
    case SC_MODE_NOTE: return 1;
    case SC_MODE_STRUM: return 2;
    default: return 0;
    }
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
    if (v < (int)e->cfg.volume_min) {
        v = (int)e->cfg.volume_min;
    }
    if (v > (int)e->cfg.volume_max) {
        v = (int)e->cfg.volume_max;
    }
    if (v != (int)e->volume) {
        e->volume = (uint8_t)v;
        out_push(out, sc_midi_cc(e->cfg.channel, SC_MIDI_CC_VOLUME, e->volume));
    }
    return out->count;
}

size_t sc_engine_strum(sc_engine_t *e, uint8_t string, uint8_t velocity, uint32_t now_ms, sc_engine_out_t *out)
{
    if (out == NULL) {
        return 0;
    }
    out_reset(out);
    if (e == NULL || e->mode != SC_MODE_STRUM || e->chord < 0 || string >= SC_CHORD_STRING_COUNT) {
        return 0;
    }
    uint8_t strings[SC_CHORD_STRING_COUNT];
    if (sc_chord_strings_ex((sc_chord_t)e->chord, e->quality, e->shift, strings) != SC_OK) {
        return 0;
    }
    if (velocity < 1) {
        velocity = 1;
    }
    if (velocity > 127) {
        velocity = 127;
    }
    if (e->cfg.triad_voicing) {
        string %= SC_CHORD_TRIAD_SIZE;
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
