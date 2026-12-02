/*
 * Single owner of the local audio output pin (GPIO 33): either hardware I2S0 PDM TX
 * polyphonic synthesis (default, sc_audio_pdm.c) or the legacy LEDC monophonic arpeggio
 * fallback / QEMU stub (sc_buzzer.c).
 *
 * Two kinds of users share it:
 *  - the music path (midi_tx) feeds polyphonic notes or arpeggio frequencies;
 *  - the feedback task plays short status patterns.
 * Status patterns always win: while one plays, music is suppressed, and
 * the music resumes smoothly on its own once the status pattern ends.
 */
#ifndef SC_BUZZER_H
#define SC_BUZZER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t hz;     /**< Tone frequency. */
    uint16_t on_ms;  /**< How long the tone sounds. */
    uint16_t off_ms; /**< Silence after the tone (0 for none). */
} sc_beep_t;

esp_err_t sc_buzzer_init(void);

/**
 * Set the monophonic music frequency in Hz and MIDI volume (0..127); 0 Hz (or out of the audible
 * range) or volume 0 silences it. Used by the LEDC arpeggio backend; no-op in PDM polyphonic mode.
 */
void sc_buzzer_music(float hz, uint8_t volume);

/** Polyphonic music hooks (used by the I2S PDM backend; no-op in LEDC arpeggio mode). */
void sc_buzzer_batch_begin(void);
void sc_buzzer_batch_end(void);
void sc_buzzer_note_on(uint8_t note, uint8_t velocity);
void sc_buzzer_note_off(uint8_t note);
void sc_buzzer_all_notes_off(void);
void sc_buzzer_set_volume(uint8_t volume);
void sc_buzzer_set_muted(bool muted);

/** Play a status pattern, blocking until it ends. Takes priority over the music. */
void sc_buzzer_status(const sc_beep_t *pattern, size_t count);

/**
 * Play a status pattern scaled by a MIDI volume level (0..127, with a soft audible floor),
 * used for proportional volume up/down feedback.
 */
void sc_buzzer_status_at_level(const sc_beep_t *pattern, size_t count, uint8_t level);

#ifdef __cplusplus
}
#endif

#endif /* SC_BUZZER_H */
