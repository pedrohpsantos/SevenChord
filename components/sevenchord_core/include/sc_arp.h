/*
 * Monophonic arpeggiator for the passive buzzer. The buzzer can sound only one
 * frequency at a time, so the held notes are played one after another, in the
 * order they were pressed, one every step_ms. A single held note simply
 * sounds continuously. Pure logic: the caller supplies elapsed time.
 */
#ifndef SC_ARP_H
#define SC_ARP_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SC_ARP_MAX_NOTES 8
#define SC_ARP_NO_NOTE 0xFF
#define SC_ARP_DEFAULT_STEP_MS 40

typedef struct {
    uint8_t notes[SC_ARP_MAX_NOTES];
    uint8_t count;
    uint8_t index;
    uint16_t step_ms;
    uint32_t phase_ms;
} sc_arp_t;

/** @p step_ms of 0 selects SC_ARP_DEFAULT_STEP_MS. */
void sc_arp_init(sc_arp_t *a, uint16_t step_ms);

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
