#ifndef SC_TONE_H
#define SC_TONE_H
#include <stdbool.h>
#include <stdint.h>

#define SC_TONE_RATE 48000u
#define SC_TONE_VOICES 3u
#define SC_TONE_RAMP 256u

#define SC_TONE_BLOCK 32u

typedef struct {
    int16_t signal;
    uint16_t bias;
} sc_tone_sample_t;

typedef struct {
    uint32_t phase[SC_TONE_VOICES], step[SC_TONE_VOICES];
    int start[SC_TONE_VOICES], target[SC_TONE_VOICES], gain[SC_TONE_VOICES];
    unsigned remaining, residual;
    bool projection, piano, damping;
    bool key_down[SC_TONE_VOICES];
    int body[SC_TONE_VOICES], hammer[SC_TONE_VOICES];
    unsigned envelope_clock;
    sc_tone_sample_t blocks[2][SC_TONE_BLOCK];
    unsigned ceiling[2], current, position, gain_from, gain_to;
} sc_tone_t;

/* A zero-initialized mixer is silent. Hz below Nyquist, zero releases the voice. Volume: 0..127. */
void sc_tone_set(sc_tone_t *tone, const float hz[SC_TONE_VOICES], uint8_t volume);
/* Two contiguous MSB-first I2S slots form one 64-bit PWM cell at 48 kHz. */
void sc_tone_frame(sc_tone_t *tone, uint32_t words[2]);
#endif
