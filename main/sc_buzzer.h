/*
 * Single owner of the passive buzzer (LEDC). Two kinds of users share it:
 *  - the music path (midi_tx + arpeggiator) sets a frequency continuously;
 *  - the feedback task plays short status patterns.
 * Status patterns always win: while one plays, music updates are ignored, and
 * the music resumes by itself on its next update.
 */
#ifndef SC_BUZZER_H
#define SC_BUZZER_H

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
 * Set the music frequency in Hz and MIDI volume (0..127); 0 Hz (or out of the audible range) or
 * volume 0 silences it. Never blocks.
 */
void sc_buzzer_music(float hz, uint8_t volume);

/** Play a status pattern, blocking until it ends. Takes priority over the music. */
void sc_buzzer_status(const sc_beep_t *pattern, size_t count);

#ifdef __cplusplus
}
#endif

#endif /* SC_BUZZER_H */
