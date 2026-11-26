/*
 * Bench script (SEVENCHORD_BENCH_SCRIPT, off by default): replaces the key and joystick
 * hardware with a repeating script injected into the REAL queues, so the whole chain
 * (chord_engine, sc_txq, midi_tx, BLE MIDI, buzzer, feedback) can be exercised on a board
 * with nothing wired. It waits for a host to enable notifications, then loops: strum a
 * chord down and up, switch to BUTTON mode and play the seven chords, move the volume,
 * return to STRUM, and every fifth cycle run a burst faster than the engine can drain.
 * Not for normal use: no GPIO or ADC input is read while it is active.
 */
#ifndef SC_BENCH_H
#define SC_BENCH_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Returns ESP_OK without doing anything when the option is off. */
esp_err_t sc_bench_start(void);

#ifdef __cplusplus
}
#endif

#endif /* SC_BENCH_H */
