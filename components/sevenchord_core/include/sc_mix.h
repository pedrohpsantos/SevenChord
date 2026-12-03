/*
 * Polyphonic PCM synthesizer for SevenChord (pure C11, hardware-independent).
 *
 * Mixes up to SC_MIX_MAX_VOICES (6) simultaneous notes — matching the 6 strings
 * of the instrument model — into signed 16-bit mono PCM samples ready for the
 * ESP32 hardware I2S PDM TX modulator on GPIO 33. Supports just-intonation chord
 * tuning, per-voice click-free attack/release envelopes, soft peak limiting, a
 * high-output speaker boost profile, and a 1-voice status tone override (boot
 * jingle, BLE, mode and volume beeps) that always takes priority over music.
 */
#ifndef SC_MIX_H
#define SC_MIX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SC_MIX_MAX_VOICES 6u
#define SC_MIX_DEFAULT_SAMPLE_RATE 32000u
#define SC_MIX_MAX_OCTAVE_SHIFT 2

typedef struct {
    uint8_t note;
    uint8_t velocity;
    bool held;
    uint16_t env;
    uint16_t pluck_env;
    uint16_t bright_env;
    uint32_t phase;
    uint32_t inc;
} sc_mix_voice_t;

typedef struct {
    uint32_t sample_rate_hz;
    int8_t octave_shift;
    bool just_intonation;
    bool speaker_boost;
    bool muted;
    uint8_t volume;
    uint16_t poly_gain;
    sc_mix_voice_t voices[SC_MIX_MAX_VOICES];
    uint16_t status_hz;
    uint16_t status_env;
    uint8_t status_level;
    uint32_t status_phase;
    uint32_t status_inc;
} sc_mix_t;

/**
 * Initialise the mixer. @p sample_rate_hz of 0 selects SC_MIX_DEFAULT_SAMPLE_RATE.
 * Starts at volume 100, octave shift 0, just intonation on, speaker boost off, unmuted.
 */
void sc_mix_init(sc_mix_t *m, uint32_t sample_rate_hz);

/**
 * Transpose music voices by @p octaves (-SC_MIX_MAX_OCTAVE_SHIFT..+SC_MIX_MAX_OCTAVE_SHIFT).
 * Status tones are never transposed. Returns false on invalid arguments.
 */
bool sc_mix_set_octave_shift(sc_mix_t *m, int octaves);

/** Enable or disable just-intonation intervals (5:4, 6:5, 3:2) when 2+ voices sound together. */
void sc_mix_set_just_intonation(sc_mix_t *m, bool enable);

/** Enable or disable higher gain + soft saturation intended for an 8-ohm speaker output. */
void sc_mix_set_speaker_boost(sc_mix_t *m, bool enable);

/** Set master volume (MIDI CC 7, clamped to 0..127). */
void sc_mix_set_volume(sc_mix_t *m, uint8_t volume);

/** Mute or unmute music voices (e.g. when a BLE MIDI host is subscribed). Status tones still sound. */
void sc_mix_set_muted(sc_mix_t *m, bool muted);

/**
 * Start or re-trigger a voice for MIDI @p note (0..127) with @p velocity (1..127).
 * Velocity 0 releases the note (MIDI convention). If all 6 voices are busy, the quietest
 * voice is stolen so new chord notes are never dropped silently.
 */
void sc_mix_note_on(sc_mix_t *m, uint8_t note, uint8_t velocity);

/** Release @p note; its envelope ramps down smoothly to silence. Unknown notes are ignored. */
void sc_mix_note_off(sc_mix_t *m, uint8_t note);

/** Release every sounding music voice smoothly. */
void sc_mix_all_notes_off(sc_mix_t *m);

/**
 * Override music with a single status tone in Hz (boot jingle, BLE, mode, volume beeps) at full
 * status level (127). Pass 0 to end the tone (ramps smoothly back to music/silence).
 */
void sc_mix_set_status_tone(sc_mix_t *m, uint16_t hz);

/**
 * Like sc_mix_set_status_tone, scaling the tone amplitude by @p level (0..127, with a soft audible
 * floor so volume-zero limit beeps can still be heard). Used for proportional volume feedback.
 */
void sc_mix_set_status_tone_level(sc_mix_t *m, uint16_t hz, uint8_t level);

/**
 * Map a MIDI volume level within [@p min_vol, @p max_vol] to a feedback tone frequency from
 * 440 Hz (minimum) to 1568 Hz (maximum). Returns 880 Hz when @p min_vol >= @p max_vol.
 */
uint16_t sc_mix_volume_feedback_hz(uint8_t volume, uint8_t min_vol, uint8_t max_vol);

/** Number of currently held music voices (0..SC_MIX_MAX_VOICES). */
size_t sc_mix_active_count(const sc_mix_t *m);

/**
 * True while the mixer still has non-zero audio to output (a status tone, an active unmuted
 * voice, or a voice finishing its release ramp). False means the audio output can safely idle.
 */
bool sc_mix_is_active(const sc_mix_t *m);

/** Render @p frames signed 16-bit mono PCM samples into @p out. */
void sc_mix_render(sc_mix_t *m, int16_t *out, size_t frames);

#ifdef __cplusplus
}
#endif

#endif /* SC_MIX_H */
