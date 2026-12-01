#include "sc_tone.h"

/* sin(x) + 0.045 sin(3x), peak-normalized. The small third harmonic adds presence
 * on small transducers without the sharp corners of a clipped trapezoid. */
static const int16_t wave[256] = {
    0,      478,    955,    1431,   1906,   2378,   2847,   3313,   3776,   4234,   4687,   5135,   5577,   6012,
    6441,   6864,   7278,   7685,   8084,   8474,   8855,   9227,   9590,   9944,   10288,  10622,  10946,  11260,
    11564,  11857,  12141,  12414,  12676,  12929,  13171,  13403,  13625,  13837,  14039,  14232,  14414,  14588,
    14752,  14907,  15054,  15191,  15320,  15441,  15554,  15658,  15755,  15845,  15927,  16001,  16069,  16130,
    16183,  16231,  16271,  16306,  16334,  16355,  16371,  16380,  16383,  16380,  16371,  16355,  16334,  16306,
    16271,  16231,  16183,  16130,  16069,  16001,  15927,  15845,  15755,  15658,  15554,  15441,  15320,  15191,
    15054,  14907,  14752,  14588,  14414,  14232,  14039,  13837,  13625,  13403,  13171,  12929,  12676,  12414,
    12141,  11857,  11564,  11260,  10946,  10622,  10288,  9944,   9590,   9227,   8855,   8474,   8084,   7685,
    7278,   6864,   6441,   6012,   5577,   5135,   4687,   4234,   3776,   3313,   2847,   2378,   1906,   1431,
    955,    478,    0,      -478,   -955,   -1431,  -1906,  -2378,  -2847,  -3313,  -3776,  -4234,  -4687,  -5135,
    -5577,  -6012,  -6441,  -6864,  -7278,  -7685,  -8084,  -8474,  -8855,  -9227,  -9590,  -9944,  -10288, -10622,
    -10946, -11260, -11564, -11857, -12141, -12414, -12676, -12929, -13171, -13403, -13625, -13837, -14039, -14232,
    -14414, -14588, -14752, -14907, -15054, -15191, -15320, -15441, -15554, -15658, -15755, -15845, -15927, -16001,
    -16069, -16130, -16183, -16231, -16271, -16306, -16334, -16355, -16371, -16380, -16383, -16380, -16371, -16355,
    -16334, -16306, -16271, -16231, -16183, -16130, -16069, -16001, -15927, -15845, -15755, -15658, -15554, -15441,
    -15320, -15191, -15054, -14907, -14752, -14588, -14414, -14232, -14039, -13837, -13625, -13403, -13171, -12929,
    -12676, -12414, -12141, -11857, -11564, -11260, -10946, -10622, -10288, -9944,  -9590,  -9227,  -8855,  -8474,
    -8084,  -7685,  -7278,  -6864,  -6441,  -6012,  -5577,  -5135,  -4687,  -4234,  -3776,  -3313,  -2847,  -2378,
    -1906,  -1431,  -955,   -478};

/* Rounded reed waveform: tanh(2.6 sin(phase)) / tanh(2.6).
 * Shape each oscillator before mixing so one pitch cannot distort another. */
static const int16_t reed[256] = {
    0,      1056,   2102,   3130,   4132,   5101,   6030,   6914,   7749,   8533,   9264,   9942,   10568,  11142,
    11668,  12146,  12581,  12974,  13329,  13648,  13936,  14194,  14426,  14633,  14819,  14985,  15133,  15266,
    15385,  15491,  15586,  15671,  15747,  15815,  15876,  15931,  15980,  16024,  16064,  16099,  16131,  16160,
    16186,  16209,  16230,  16249,  16266,  16282,  16295,  16308,  16319,  16329,  16338,  16346,  16353,  16359,
    16364,  16369,  16373,  16376,  16378,  16380,  16382,  16383,  16383,  16383,  16382,  16380,  16378,  16376,
    16373,  16369,  16364,  16359,  16353,  16346,  16338,  16329,  16319,  16308,  16295,  16282,  16266,  16249,
    16230,  16209,  16186,  16160,  16131,  16099,  16064,  16024,  15980,  15931,  15876,  15815,  15747,  15671,
    15586,  15491,  15385,  15266,  15133,  14985,  14819,  14633,  14426,  14194,  13936,  13648,  13329,  12974,
    12581,  12146,  11668,  11142,  10568,  9942,   9264,   8533,   7749,   6914,   6030,   5101,   4132,   3130,
    2102,   1056,   0,      -1056,  -2102,  -3130,  -4132,  -5101,  -6030,  -6914,  -7749,  -8533,  -9264,  -9942,
    -10568, -11142, -11668, -12146, -12581, -12974, -13329, -13648, -13936, -14194, -14426, -14633, -14819, -14985,
    -15133, -15266, -15385, -15491, -15586, -15671, -15747, -15815, -15876, -15931, -15980, -16024, -16064, -16099,
    -16131, -16160, -16186, -16209, -16230, -16249, -16266, -16282, -16295, -16308, -16319, -16329, -16338, -16346,
    -16353, -16359, -16364, -16369, -16373, -16376, -16378, -16380, -16382, -16383, -16383, -16383, -16382, -16380,
    -16378, -16376, -16373, -16369, -16364, -16359, -16353, -16346, -16338, -16329, -16319, -16308, -16295, -16282,
    -16266, -16249, -16230, -16209, -16186, -16160, -16131, -16099, -16064, -16024, -15980, -15931, -15876, -15815,
    -15747, -15671, -15586, -15491, -15385, -15266, -15133, -14985, -14819, -14633, -14426, -14194, -13936, -13648,
    -13329, -12974, -12581, -12146, -11668, -11142, -10568, -9942,  -9264,  -8533,  -7749,  -6914,  -6030,  -5101,
    -4132,  -3130,  -2102,  -1056};

void sc_tone_set(sc_tone_t *tone, const float hz[SC_TONE_VOICES], uint8_t volume)
{
    unsigned voices = 0;
    for (unsigned i = 0; i < SC_TONE_VOICES; ++i)
        voices += hz[i] > 0;
    int level = voices ? (int)(16384u * volume / (127u * voices)) : 0;
    for (unsigned i = 0; i < SC_TONE_VOICES; ++i) {
        tone->start[i] = tone->gain[i];
        tone->target[i] = hz[i] > 0 ? level : 0;
        if (hz[i] > 0) {
            /* Keep phase through legato. A released voice keeps its frequency during decay. */
            uint32_t step = (uint32_t)(hz[i] * (4294967296.0f / (float)SC_TONE_RATE) + 0.5f);
            if (tone->piano && (!tone->key_down[i] || step != tone->step[i])) {
                tone->body[i] = 32768;
                tone->hammer[i] = 32768;
            }
            tone->step[i] = step;
        }
        tone->key_down[i] = hz[i] > 0;
    }
    tone->damping = tone->piano && !voices;
    tone->remaining = tone->damping ? 2048u : SC_TONE_RAMP;
}

static uint32_t high_bits(unsigned count)
{
    return count ? UINT32_MAX << (32u - count) : 0;
}

/* Three quarters fundamental, one quarter hammer colour. The bounded sum
 * preserves headroom even when all three notes start together. A 32-sample
 * control tick sets time constants of about 1.37 s and 85 ms at 48 kHz. */
static int piano_sample(sc_tone_t *tone, unsigned i, unsigned phase)
{
    if (tone->envelope_clock == 0) {
        tone->body[i] -= (tone->body[i] + 2047) >> 11;
        tone->hammer[i] -= (tone->hammer[i] + 127) >> 7;
    }
    int hammer = (2 * wave[(phase * 2) & 255u] + wave[(phase * 3) & 255u] + wave[(phase * 4) & 255u]) / 4;
    return (3 * wave[phase] * tone->body[i] + hammer * tone->hammer[i]) / 131072;
}

/* Separate the audio from the PWM bias so boosting the mix cannot raise the DC offset. */
static sc_tone_sample_t mix(sc_tone_t *tone, unsigned *voices)
{
    if (tone->remaining)
        --tone->remaining;
    const int16_t *table = tone->projection ? reed : wave;
    int sum = 0, bias = 0;
    *voices = 0;
    for (unsigned i = 0; i < SC_TONE_VOICES; ++i) {
        int delta = (tone->start[i] - tone->target[i]) * (int)tone->remaining;
        int gain = tone->target[i] + (tone->damping ? delta / 2048 : delta / (int)SC_TONE_RAMP);
        tone->gain[i] = gain;
        *voices += gain > 0;
        unsigned phase = tone->phase[i] >> 24;
        sum += gain * (tone->piano ? piano_sample(tone, i, phase) : table[phase]);
        bias += gain;
        tone->phase[i] += tone->step[i];
    }
    tone->envelope_clock = (tone->envelope_clock + 1u) & 31u;
    return (sc_tone_sample_t){.signal = (int16_t)(sum / 16384), .bias = (uint16_t)bias};
}

#define UNITY 1024u
#define MAX_BOOST 1843u /* 1.8x when both adjacent blocks have room. */
#define RELEASE_STEP 192u

static void fill_block(sc_tone_t *tone, unsigned block)
{
    unsigned ceiling = MAX_BOOST;
    for (unsigned i = 0; i < SC_TONE_BLOCK; ++i) {
        unsigned voices;
        const sc_tone_sample_t s = mix(tone, &voices);
        tone->blocks[block][i] = s;
        unsigned magnitude = (unsigned)(s.signal < 0 ? -s.signal : s.signal);
        if (voices < 2)
            ceiling = UNITY;
        if (magnitude * ceiling > UNITY * s.bias)
            ceiling = UNITY * s.bias / magnitude;
    }
    tone->ceiling[block] = ceiling;
}

static unsigned minimum(unsigned a, unsigned b)
{
    return a < b ? a : b;
}

void sc_tone_frame(sc_tone_t *tone, uint32_t words[2])
{
    sc_tone_sample_t sample;
    if (tone->projection) {
        if (tone->position == 0) {
            if (!tone->gain_to) {
                fill_block(tone, tone->current);
                tone->gain_to = UNITY;
            }
            unsigned next = 1u - tone->current;
            fill_block(tone, next);
            tone->gain_from = tone->gain_to;
            tone->gain_to =
                minimum(minimum(tone->ceiling[tone->current], tone->ceiling[next]), tone->gain_from + RELEASE_STEP);
        }
        sample = tone->blocks[tone->current][tone->position];
        unsigned gain =
            (tone->gain_from * (SC_TONE_BLOCK - tone->position) + tone->gain_to * tone->position) / SC_TONE_BLOCK;
        sample.signal = (int16_t)((int)sample.signal * (int)gain / (int)UNITY);
        /* A soft knee lifts quieter parts of a chord, with zero added gain at its peak. */
        if (sample.bias != 0) {
            int magnitude = sample.signal < 0 ? -sample.signal : sample.signal;
            sample.signal = (int16_t)(sample.signal + sample.signal * (sample.bias - magnitude) / (2 * sample.bias));
        }
        if (++tone->position == SC_TONE_BLOCK) {
            tone->position = 0;
            tone->current = 1u - tone->current;
        }
    } else {
        unsigned voices;
        sample = mix(tone, &voices);
    }
    unsigned total = (unsigned)((int)sample.bias + sample.signal) + tone->residual;
    unsigned width = total >> 9;
    tone->residual = total & 511u;
    if (width > 64u)
        width = 64u;
    words[0] = high_bits(width < 32u ? width : 32u);
    words[1] = high_bits(width > 32u ? width - 32u : 0u);
}
