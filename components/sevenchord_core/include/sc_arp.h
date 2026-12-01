/*
 * Monophonic arpeggiator for the passive buzzer. The buzzer can sound only one
 * frequency at a time, so the held notes are played one after another, in the
 * order they were pressed, one every step_ms. A single held note simply
 * sounds continuously. Pure logic: the caller supplies elapsed time.
 */
#ifndef SC_ARP_H
#define SC_ARP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SC_ARP_MAX_NOTES 8
#define SC_ARP_NO_NOTE 0xFF
#define SC_ARP_DEFAULT_STEP_MS 40
#define SC_ARP_MAX_OCTAVE_SHIFT 2

typedef struct {
    uint8_t notes[SC_ARP_MAX_NOTES];
    uint8_t count;
    uint8_t index;
    int8_t octave_shift;
    uint16_t step_ms;
    uint16_t gate_ms;
    bool just_intonation;
    uint32_t phase_ms;
} sc_arp_t;

/** @p step_ms of 0 selects SC_ARP_DEFAULT_STEP_MS. Octave shift, gate and just intonation start off. */
void sc_arp_init(sc_arp_t *a, uint16_t step_ms);

/**
 * Silence the final @p gate_ms of each arpeggio step when 2+ notes are held, giving chord notes a
 * clean plucked articulation while keeping single notes continuous. Returns false if @p a is NULL
 * or @p gate_ms >= step_ms.
 */
bool sc_arp_set_gate_ms(sc_arp_t *a, uint16_t gate_ms);

/**
 * When enabled and 2+ notes are held, tune chord intervals relative to the lowest held note using
 * pure harmonic ratios (5:4 major 3rd, 6:5 minor 3rd, 3:2 fifth) instead of 12-TET.
 */
void sc_arp_set_just_intonation(sc_arp_t *a, bool enable);

/**
 * Transpose the frequency returned by sc_arp_tick by @p octaves (frequency x 2^octaves), for a
 * buzzer that sounds weak in the low register. It only affects the returned frequency: the held
 * MIDI notes are unchanged. Returns false (and keeps the previous value) when @p octaves is outside
 * -SC_ARP_MAX_OCTAVE_SHIFT..+SC_ARP_MAX_OCTAVE_SHIFT or @p a is NULL.
 */
bool sc_arp_set_octave_shift(sc_arp_t *a, int octaves);

/** Add a held note (ignored if already held or above 127). The oldest is dropped when full. */
void sc_arp_note_on(sc_arp_t *a, uint8_t note);

/** Release a note; unknown notes are ignored. */
void sc_arp_note_off(sc_arp_t *a, uint8_t note);

/** Release every note. */
void sc_arp_clear(sc_arp_t *a);

/**
 * Advance time and return the frequency to sound.
 *
 * @param dt_ms  Milliseconds since the previous call.
 * @return Frequency in Hz, or 0 when no note is held (buzzer off).
 */
float sc_arp_tick(sc_arp_t *a, uint32_t dt_ms);

/** MIDI note currently selected, or SC_ARP_NO_NOTE. */
uint8_t sc_arp_current_note(const sc_arp_t *a);

size_t sc_arp_count(const sc_arp_t *a);

#ifdef __cplusplus
}
#endif

#endif /* SC_ARP_H */
