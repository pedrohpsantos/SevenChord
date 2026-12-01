/*
 * Chord engine: the single owner of the musical state (mode, selected chord,
 * variation, volume, sounding notes). Pure logic fed with already-debounced events; it
 * writes MIDI messages into a caller-supplied buffer. Time is a monotonic
 * millisecond counter passed in by the caller (wrap-safe).
 *
 * Modes (the joystick button switches them, see sc_engine_joy_click):
 *  - BUTTON: hold a chord key and the whole chord sounds at once. The joystick DIRECTION held
 *            at the same time picks the variation: up = natural, down = minor, left = sharp,
 *            right = flat. Changing direction while the key is held re-sounds the new variation.
 *  - NOTE:   like BUTTON, but only the root note sounds (a "dry" note); left / right = sharp / flat.
 *  - STRUM:  the keys select the chord and the joystick Y axis plays the strings; the X axis
 *            gives sharp (left) or flat (right).
 *
 * Guarantees:
 *  - every Note On the engine emits is followed by exactly one Note Off, whatever ends the
 *    note: key release, new chord, variation or mode change, timeout or link loss. A Note Off
 *    always uses the note that was started, never a recomputed one;
 *  - one call never emits more than SC_ENGINE_MAX_OUT messages.
 */
#ifndef SC_ENGINE_H
#define SC_ENGINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sc_dir.h"
#include "sc_midi.h"
#include "sevenchord_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Worst case is 6 Note Off + 6 Note On (a chord or variation change in BUTTON mode). */
#define SC_ENGINE_MAX_OUT 16

typedef enum {
    SC_MODE_STRUM = 0, /**< Keys select the chord, the joystick plays the strings. */
    SC_MODE_BUTTON,    /**< Holding a key sounds the whole chord; the joystick direction picks the variation. */
    SC_MODE_NOTE       /**< Holding a key sounds only its root note; left / right = sharp / flat. */
} sc_mode_t;

typedef struct {
    sc_midi_msg_t msgs[SC_ENGINE_MAX_OUT];
    size_t count;
} sc_engine_out_t;

typedef struct {
    uint8_t channel;           /**< MIDI channel 0..15. */
    uint8_t volume_step;       /**< 1..127 per volume button press. */
    uint8_t volume_init;       /**< 0..127, sent as CC 7 on link up (brought inside min..max). */
    uint8_t volume_min;        /**< Lowest volume the buttons can reach, 0..volume_max. */
    uint8_t volume_max;        /**< Highest volume the buttons can reach, volume_min..127. */
    uint8_t program;           /**< 0..127, sent as Program Change on link up. */
    uint8_t button_velocity;   /**< 1..127 used for BUTTON and NOTE mode notes. */
    uint32_t note_timeout_ms;  /**< Safety net for held (BUTTON, NOTE) notes; >= 1. */
    uint32_t strum_sustain_ms; /**< How long a strummed string rings; >= 1. */
    sc_mode_t initial_mode;    /**< Mode after sc_engine_init. */
    bool triad_voicing;        /**< Use three voices; the upper three strum zones repeat the triad. */
} sc_engine_config_t;

typedef struct {
    sc_engine_config_t cfg;
    sc_mode_t mode;
    bool link_up;
    int8_t chord;         /**< Selected chord, or -1. */
    sc_dir_t dir;         /**< Last joystick direction reported. */
    sc_quality_t quality; /**< Variation: major or minor. */
    int8_t shift;         /**< Variation: -1 flat, 0 natural, +1 sharp. */
    uint8_t volume;
    bool key_held[SC_CHORD_COUNT];
    struct {
        bool active;
        uint8_t note;
        uint32_t deadline_ms;
    } str[SC_CHORD_STRING_COUNT];
} sc_engine_t;

/**
 * Defaults: channel 0, step 8, volume 100 (range 0..127), program 0, velocity 100,
 * 10 s / 800 ms, initial mode STRUM.
 */
sc_engine_config_t sc_engine_default_config(void);

sc_err_t sc_engine_init(sc_engine_t *e, const sc_engine_config_t *cfg);

/** Chord key edge. Invalid chords are ignored. */
size_t sc_engine_key(sc_engine_t *e, sc_chord_t chord, bool pressed, uint32_t now_ms, sc_engine_out_t *out);

/**
 * Joystick direction changed (already debounced by the caller).
 *  - BUTTON / NOTE: up = natural, down = minor, left = sharp, right = flat; the centre keeps the
 *    current variation. If a key is held and the notes would change, they are re-sounded.
 *  - STRUM: only the X axis counts (left = sharp, right = flat, anything else natural); the
 *    notes already ringing are not touched.
 * The variation goes back to natural when the held key is released (BUTTON / NOTE).
 */
size_t sc_engine_direction(sc_engine_t *e, sc_dir_t dir, uint32_t now_ms, sc_engine_out_t *out);

/**
 * Joystick-button release. A short click switches BUTTON <-> NOTE (from STRUM: to BUTTON). A
 * long press switches STRUM <-> BUTTON (from NOTE: to STRUM). Everything is silenced first.
 */
size_t sc_engine_joy_click(sc_engine_t *e, bool long_press, sc_engine_out_t *out);

/** Switch STRUM <-> BUTTON (from NOTE: to STRUM), silencing everything first. */
size_t sc_engine_mode_toggle(sc_engine_t *e, sc_engine_out_t *out);

/** Position of the current mode for the status beeps: BUTTON 0, NOTE 1, STRUM 2; 0 for NULL. */
int sc_engine_mode_position(const sc_engine_t *e);

/**
 * Volume button press: delta > 0 raises, delta < 0 lowers by volume_step,
 * saturating at volume_min..volume_max. Emits CC 7 only when the value changes, so a return
 * value of 0 with delta != 0 means the limit was reached (the caller can signal it).
 */
size_t sc_engine_volume(sc_engine_t *e, int delta, sc_engine_out_t *out);

/** Strum event (STRUM mode, chord selected). velocity is clamped to 1..127. */
size_t sc_engine_strum(sc_engine_t *e, uint8_t string, uint8_t velocity, uint32_t now_ms, sc_engine_out_t *out);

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
