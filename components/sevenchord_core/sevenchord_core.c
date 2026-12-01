#include "sevenchord_core.h"

#include <stdbool.h>
#include <math.h>
#include <stddef.h>

#define SC_ROOT_BASE 60

static const uint8_t k_root_offsets[SC_CHORD_COUNT] = {0, 2, 4, 5, 7, 9, 11};
static const uint8_t k_triad_intervals[SC_CHORD_TRIAD_SIZE] = {0, 4, 7};
static const char *const k_chord_names[SC_CHORD_COUNT] = {"C", "D", "E", "F", "G", "A", "B"};

/*
 * The enum's underlying type is implementation-defined, so the cast to
 * unsigned makes negative values wrap to large numbers and fail the range
 * check, whatever the signedness of the underlying type.
 */
static bool chord_is_valid(sc_chord_t chord)
{
    return (unsigned)chord < (unsigned)SC_CHORD_COUNT;
}

sc_err_t sc_chord_root_note(sc_chord_t chord, uint8_t *out_note)
{
    if (out_note == NULL || !chord_is_valid(chord)) {
        return SC_ERR_INVALID_ARG;
    }
    *out_note = (uint8_t)(SC_ROOT_BASE + k_root_offsets[chord]);
    return SC_OK;
}

sc_err_t sc_chord_triad(sc_chord_t chord, uint8_t out_notes[SC_CHORD_TRIAD_SIZE])
{
    if (out_notes == NULL || !chord_is_valid(chord)) {
        return SC_ERR_INVALID_ARG;
    }
    const uint8_t root = (uint8_t)(SC_ROOT_BASE + k_root_offsets[chord]);
    for (size_t i = 0; i < SC_CHORD_TRIAD_SIZE; i++) {
        out_notes[i] = (uint8_t)(root + k_triad_intervals[i]);
    }
    return SC_OK;
}

const char *sc_chord_name(sc_chord_t chord)
{
    if (!chord_is_valid(chord)) {
        return NULL;
    }
    return k_chord_names[chord];
}

sc_err_t sc_chord_strings(sc_chord_t chord, uint8_t out_notes[SC_CHORD_STRING_COUNT])
{
    if (out_notes == NULL || !chord_is_valid(chord)) {
        return SC_ERR_INVALID_ARG;
    }
    const uint8_t root = (uint8_t)(SC_ROOT_BASE + k_root_offsets[chord]);
    for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        out_notes[i] = (uint8_t)(root + k_triad_intervals[i % SC_CHORD_TRIAD_SIZE] + 12 * (i / SC_CHORD_TRIAD_SIZE));
    }
    return SC_OK;
}

static const uint8_t k_minor_intervals[SC_CHORD_TRIAD_SIZE] = {0, 3, 7};

sc_err_t sc_chord_strings_ex(sc_chord_t chord, sc_quality_t quality, int shift,
                             uint8_t out_notes[SC_CHORD_STRING_COUNT])
{
    if (out_notes == NULL || !chord_is_valid(chord) || (unsigned)quality >= (unsigned)SC_QUALITY_COUNT ||
        shift < -SC_SHIFT_MAX || shift > SC_SHIFT_MAX) {
        return SC_ERR_INVALID_ARG;
    }
    const uint8_t *intervals = (quality == SC_QUALITY_MINOR) ? k_minor_intervals : k_triad_intervals;
    const int root = SC_ROOT_BASE + k_root_offsets[chord] + shift;
    for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        out_notes[i] = (uint8_t)(root + intervals[i % SC_CHORD_TRIAD_SIZE] + 12 * (int)(i / SC_CHORD_TRIAD_SIZE));
    }
    return SC_OK;
}

float sc_midi_note_freq_hz(uint8_t note)
{
    if (note > 127) {
        return 0.0f;
    }
    return 440.0f * powf(2.0f, ((float)note - 69.0f) / 12.0f);
}

uint16_t sc_buzzer_duty_for_hz(float hz, uint8_t volume, uint8_t base_duty_pct, uint16_t max_duty)
{
    if (hz <= 0.0f || volume == 0u || base_duty_pct == 0u || max_duty == 0u) {
        return 0u;
    }
    const uint8_t vol = (volume > 127u) ? 127u : volume;
    float scale = 1.0f;
    if (hz < 1050.0f) {
        scale = 1050.0f / hz;
        if (scale > 2.4f) {
            scale = 2.4f;
        }
    } else if (hz > 1150.0f) {
        scale = 1150.0f / hz;
        if (scale < 0.5f) {
            scale = 0.5f;
        }
    }
    float pct = (float)base_duty_pct * scale * ((float)vol / 100.0f);
    if (pct > 33.0f) {
        pct = 33.0f;
    }
    const uint32_t raw = (uint32_t)((pct * (float)max_duty) / 100.0f + 0.5f);
    return (raw == 0u) ? 1u : (uint16_t)raw;
}
