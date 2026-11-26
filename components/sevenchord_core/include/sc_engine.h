/*
 * Chord engine: the single owner of the musical state (mode, selected chord,
 * volume, sounding notes). Pure logic fed with already-debounced events; it
 * writes MIDI messages into a caller-supplied buffer. Time is a monotonic
 * millisecond counter passed in by the caller (wrap-safe).
 *
 * Guarantees:
 *  - every Note On the engine emits is followed by exactly one Note Off,
 *    whatever ends the note: key release, new chord, mode change, timeout or
 *    link loss;
 *  - one call never emits more than SC_ENGINE_MAX_OUT messages.
 */
#ifndef SC_ENGINE_H
#define SC_ENGINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sc_midi.h"
#include "sevenchord_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Worst case is 6 Note Off + 6 Note On (a chord change in BUTTON mode). */
#define SC_ENGINE_MAX_OUT 16

typedef enum {
    SC_MODE_STRUM = 0,  /**< Keys select the chord, the joystick plays the strings. */
    SC_MODE_BUTTON      /**< Pressing a key plays the whole chord. */
} sc_mode_t;

typedef struct {
    sc_midi_msg_t msgs[SC_ENGINE_MAX_OUT];
    size_t count;
} sc_engine_out_t;

typedef struct {
    uint8_t channel;           /**< MIDI channel 0..15. */
    uint8_t volume_step;       /**< 1..127 per volume button press. */
    uint8_t volume_init;       /**< 0..127, sent as CC 7 on link up. */
    uint8_t program;           /**< 0..127, sent as Program Change on link up. */
    uint8_t button_velocity;   /**< 1..127 used for BUTTON mode notes. */
    uint32_t note_timeout_ms;  /**< Safety net for held (BUTTON) notes; >= 1. */
    uint32_t strum_sustain_ms; /**< How long a strummed string rings; >= 1. */
} sc_engine_config_t;

typedef struct {
    sc_engine_config_t cfg;
    sc_mode_t mode;
    bool link_up;
    int8_t chord; /**< Selected chord, or -1. */
    uint8_t volume;
    bool key_held[SC_CHORD_COUNT];
    struct {
        bool active;
        uint8_t note;
        uint32_t deadline_ms;
    } str[SC_CHORD_STRING_COUNT];
} sc_engine_t;

/** Defaults: channel 0, step 8, volume 100, program 0, velocity 100, 10 s / 800 ms. */
sc_engine_config_t sc_engine_default_config(void);

sc_err_t sc_engine_init(sc_engine_t *e, const sc_engine_config_t *cfg);

/** Chord key edge. Invalid chords are ignored. */
size_t sc_engine_key(sc_engine_t *e, sc_chord_t chord, bool pressed, uint32_t now_ms,
                     sc_engine_out_t *out);

/** Joystick-button press: switch STRUM <-> BUTTON, silencing everything first. */
size_t sc_engine_mode_toggle(sc_engine_t *e, sc_engine_out_t *out);

/**
 * Volume button press: delta > 0 raises, delta < 0 lowers by volume_step,
 * saturating at 0..127. Emits CC 7 only when the value changes.
 */
size_t sc_engine_volume(sc_engine_t *e, int delta, sc_engine_out_t *out);

/** Strum event (STRUM mode, chord selected). velocity is clamped to 1..127. */
size_t sc_engine_strum(sc_engine_t *e, uint8_t string, uint8_t velocity, uint32_t now_ms,
                       sc_engine_out_t *out);

/** Periodic call: ends notes whose deadline has passed. */
size_t sc_engine_tick(sc_engine_t *e, uint32_t now_ms, sc_engine_out_t *out);

/**
 * Link state change. Down: silence everything and release keys. Up: silence,
 * then CC 123 (All Notes Off), Program Change and CC 7 to resynchronise the host.
 */
size_t sc_engine_link(sc_engine_t *e, bool up, sc_engine_out_t *out);

size_t sc_engine_active_notes(const sc_engine_t *e);

#ifdef __cplusplus
}
#endif

#endif /* SC_ENGINE_H */
