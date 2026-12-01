/*
 * SevenChord core: hardware-independent music logic.
 *
 * This header must stay free of ESP-IDF, FreeRTOS and peripheral
 * dependencies so that the component can be tested on the host.
 */
#ifndef SEVENCHORD_CORE_H
#define SEVENCHORD_CORE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The seven fixed major chords, in key order (C, D, E, F, G, A, B). */
typedef enum {
    SC_CHORD_C = 0,
    SC_CHORD_D,
    SC_CHORD_E,
    SC_CHORD_F,
    SC_CHORD_G,
    SC_CHORD_A,
    SC_CHORD_B,
    SC_CHORD_COUNT /**< Number of chords; not a valid chord. */
} sc_chord_t;

/** Number of notes in a major triad. */
#define SC_CHORD_TRIAD_SIZE 3

/** Result codes of the core API. */
typedef enum {
    SC_OK = 0,
    SC_ERR_INVALID_ARG = -1,
    SC_ERR_FULL = -2 /**< A bounded queue refused a message. */
} sc_err_t;

/**
 * Get the MIDI root note of a chord: 60 + {0, 2, 4, 5, 7, 9, 11}.
 *
 * @param chord     Chord to query.
 * @param out_note  Receives the MIDI note number. Left untouched on error.
 * @return SC_OK, or SC_ERR_INVALID_ARG if @p chord is not a valid chord
 *         (negative or >= SC_CHORD_COUNT) or @p out_note is NULL.
 */
sc_err_t sc_chord_root_note(sc_chord_t chord, uint8_t *out_note);

/**
 * Get the MIDI notes of a major triad: root + {0, 4, 7}.
 *
 * @param chord      Chord to query.
 * @param out_notes  Receives SC_CHORD_TRIAD_SIZE notes. Left untouched on error.
 * @return SC_OK, or SC_ERR_INVALID_ARG if @p chord is not a valid chord
 *         or @p out_notes is NULL.
 */
sc_err_t sc_chord_triad(sc_chord_t chord, uint8_t out_notes[SC_CHORD_TRIAD_SIZE]);

/**
 * Get the chord name ("C".."B").
 *
 * @return A static string, or NULL if @p chord is not a valid chord.
 */
const char *sc_chord_name(sc_chord_t chord);

/** Number of strings (notes) of the six-pad instrument model. */
#define SC_CHORD_STRING_COUNT 6

/**
 * Get the six strings of a chord: note[i] = root + {0, 4, 7}[i % 3] + 12 * (i / 3).
 *
 * @param chord      Chord to query.
 * @param out_notes  Receives SC_CHORD_STRING_COUNT MIDI notes, lowest first.
 *                   Left untouched on error.
 * @return SC_OK, or SC_ERR_INVALID_ARG if @p chord is not valid or @p out_notes is NULL.
 */
sc_err_t sc_chord_strings(sc_chord_t chord, uint8_t out_notes[SC_CHORD_STRING_COUNT]);

/** Triad quality: major is root + {0, 4, 7}, minor is root + {0, 3, 7}. */
typedef enum {
    SC_QUALITY_MAJOR = 0,
    SC_QUALITY_MINOR,
    SC_QUALITY_COUNT /**< Number of qualities; not a valid quality. */
} sc_quality_t;

/** Largest accidental, in semitones, either way (flat = -1, sharp = +1). */
#define SC_SHIFT_MAX 1

/**
 * Like sc_chord_strings, for a given triad quality and an accidental: every string is
 * transposed by @p shift semitones (-SC_SHIFT_MAX..+SC_SHIFT_MAX).
 *
 * @return SC_OK, or SC_ERR_INVALID_ARG if @p chord, @p quality or @p shift is out of range or
 *         @p out_notes is NULL (the output is then left untouched).
 */
sc_err_t sc_chord_strings_ex(sc_chord_t chord, sc_quality_t quality, int shift,
                             uint8_t out_notes[SC_CHORD_STRING_COUNT]);

/**
 * Convert a MIDI note to its frequency: 440 * 2^((note - 69) / 12).
 *
 * @return Frequency in Hz, or 0 if @p note is above 127.
 */
float sc_midi_note_freq_hz(uint8_t note);

/**
 * Compute a frequency-compensated LEDC PWM duty for a passive buzzer.
 *
 * Boosts lower notes (up to 33 % duty, where 3rd/6th/9th harmonics vanish) so the fundamental has
 * body, tapers high notes approaching the buzzer's ~2.2 kHz mechanical resonance, and scales by
 * MIDI volume (0..127, referenced to 100). Returns 0 when silent or any input is invalid.
 */
uint16_t sc_buzzer_duty_for_hz(float hz, uint8_t volume, uint8_t base_duty_pct, uint16_t max_duty);

#ifdef __cplusplus
}
#endif

#endif /* SEVENCHORD_CORE_H */
