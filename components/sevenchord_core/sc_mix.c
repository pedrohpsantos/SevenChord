#include "sc_mix.h"

#include <string.h>

#include "sevenchord_core.h"

/*
 * Dual 256-sample zero-DC wavetables for plucked acoustic string synthesis:
 *   - k_wave_body:  0.84*sin(x) + 0.13*sin(2x) + 0.03*sin(3x)
 *                   Warm woody string resonance after the pick/finger transient fades.
 *   - k_wave_pluck: 0.42*sin(x) + 0.27*sin(2x) + 0.16*sin(3x) + 0.09*sin(4x) + 0.04*sin(5x) + 0.02*sin(6x)
 *                   Rich plucked-string attack harmonics that damp exponentially into k_wave_body.
 * Both tables are peak-normalized to +/-32767 and strictly odd-symmetric (sum = 0).
 */
static const int16_t k_wave_body[256] = {
    0,      1115,   2229,   3340,   4446,   5546,   6639,   7722,   8795,   9857,   10905,  11939,  12957,  13958,
    14941,  15904,  16846,  17768,  18666,  19541,  20392,  21217,  22016,  22789,  23534,  24252,  24941,  25601,
    26232,  26834,  27406,  27948,  28460,  28942,  29395,  29817,  30209,  30572,  30905,  31210,  31486,  31733,
    31952,  32144,  32309,  32448,  32561,  32649,  32712,  32751,  32767,  32760,  32732,  32682,  32612,  32522,
    32413,  32285,  32140,  31978,  31799,  31605,  31396,  31173,  30936,  30686,  30423,  30148,  29862,  29565,
    29257,  28940,  28612,  28276,  27931,  27577,  27215,  26845,  26467,  26082,  25690,  25291,  24885,  24472,
    24053,  23627,  23195,  22756,  22311,  21860,  21403,  20940,  20470,  19994,  19512,  19024,  18530,  18030,
    17524,  17012,  16493,  15969,  15439,  14902,  14360,  13812,  13259,  12700,  12135,  11565,  10990,  10410,
    9825,   9235,   8641,   8043,   7440,   6834,   6224,   5611,   4995,   4377,   3756,   3133,   2509,   1883,
    1256,   628,    0,      -628,   -1256,  -1883,  -2509,  -3133,  -3756,  -4377,  -4995,  -5611,  -6224,  -6834,
    -7440,  -8043,  -8641,  -9235,  -9825,  -10410, -10990, -11565, -12135, -12700, -13259, -13812, -14360, -14902,
    -15439, -15969, -16493, -17012, -17524, -18030, -18530, -19024, -19512, -19994, -20470, -20940, -21403, -21860,
    -22311, -22756, -23195, -23627, -24053, -24472, -24885, -25291, -25690, -26082, -26467, -26845, -27215, -27577,
    -27931, -28276, -28612, -28940, -29257, -29565, -29862, -30148, -30423, -30686, -30936, -31173, -31396, -31605,
    -31799, -31978, -32140, -32285, -32413, -32522, -32612, -32682, -32732, -32760, -32767, -32751, -32712, -32649,
    -32561, -32448, -32309, -32144, -31952, -31733, -31486, -31210, -30905, -30572, -30209, -29817, -29395, -28942,
    -28460, -27948, -27406, -26834, -26232, -25601, -24941, -24252, -23534, -22789, -22016, -21217, -20392, -19541,
    -18666, -17768, -16846, -15904, -14941, -13958, -12957, -11939, -10905, -9857,  -8795,  -7722,  -6639,  -5546,
    -4446,  -3340,  -2229,  -1115,
};

static const int16_t k_wave_pluck[256] = {
    0,      2416,   4818,   7189,   9516,   11785,  13981,  16093,  18109,  20018,  21812,  23481,  25019,  26422,
    27684,  28803,  29779,  30612,  31302,  31853,  32270,  32557,  32720,  32767,  32705,  32543,  32290,  31954,
    31546,  31074,  30549,  29979,  29374,  28741,  28089,  27425,  26757,  26090,  25429,  24779,  24144,  23528,
    22931,  22357,  21806,  21278,  20773,  20291,  19830,  19389,  18966,  18560,  18168,  17788,  17419,  17057,
    16703,  16353,  16006,  15661,  15318,  14975,  14632,  14289,  13947,  13605,  13264,  12925,  12589,  12257,
    11930,  11609,  11295,  10989,  10692,  10405,  10128,  9862,   9608,   9364,   9132,   8910,   8698,   8495,
    8301,   8113,   7932,   7754,   7580,   7407,   7234,   7060,   6884,   6703,   6518,   6327,   6129,   5925,
    5713,   5494,   5268,   5036,   4797,   4554,   4307,   4056,   3805,   3553,   3303,   3055,   2812,   2575,
    2345,   2123,   1911,   1709,   1517,   1338,   1169,   1012,   867,    732,    607,    491,    383,    281,
    185,    92,     0,      -92,    -185,   -281,   -383,   -491,   -607,   -732,   -867,   -1012,  -1169,  -1338,
    -1517,  -1709,  -1911,  -2123,  -2345,  -2575,  -2812,  -3055,  -3303,  -3553,  -3805,  -4056,  -4307,  -4554,
    -4797,  -5036,  -5268,  -5494,  -5713,  -5925,  -6129,  -6327,  -6518,  -6703,  -6884,  -7060,  -7234,  -7407,
    -7580,  -7754,  -7932,  -8113,  -8301,  -8495,  -8698,  -8910,  -9132,  -9364,  -9608,  -9862,  -10128, -10405,
    -10692, -10989, -11295, -11609, -11930, -12257, -12589, -12925, -13264, -13605, -13947, -14289, -14632, -14975,
    -15318, -15661, -16006, -16353, -16703, -17057, -17419, -17788, -18168, -18560, -18966, -19389, -19830, -20291,
    -20773, -21278, -21806, -22357, -22931, -23528, -24144, -24779, -25429, -26090, -26757, -27425, -28089, -28741,
    -29374, -29979, -30549, -31074, -31546, -31954, -32290, -32543, -32705, -32767, -32720, -32557, -32270, -31853,
    -31302, -30612, -29779, -28803, -27684, -26422, -25019, -23481, -21812, -20018, -18109, -16093, -13981, -11785,
    -9516,  -7189,  -4818,  -2416,
};

#define ENV_MAX 32767u
#define PLUCK_SUSTAIN 20316u /* ~62 % warm string sustain after natural initial pluck decay */
#define GAIN_NORMAL 115
#define GAIN_SPEAKER 190
#define POLY_GAIN_UNITY 256u
#define STATUS_AMP_NORMAL 12000
#define STATUS_AMP_SPEAKER 24000
#define STATUS_LEVEL_MIN 18u
#define STATUS_LEVEL_MAX 127u
#define VOL_FB_MIN_HZ 440u
#define VOL_FB_MAX_HZ 1568u
#define LIMIT_KNEE 24576
#define LIMIT_HEADROOM 8191

/* Equal-power polyphonic headroom scaling (Q8, ~256 / sqrt(voices)) to prevent 6-voice clipping/IMD. */
static const uint16_t k_poly_scale[SC_MIX_MAX_VOICES + 1u] = {256u, 256u, 181u, 148u, 128u, 114u, 105u};

static uint32_t rate_div(uint32_t sample_rate_hz, uint32_t divisor)
{
    const uint32_t q = sample_rate_hz / divisor;
    return (q > 0u) ? q : 1u;
}

static uint32_t freq_to_inc(float hz, uint32_t sample_rate_hz)
{
    const float max_hz = 0.45f * (float)sample_rate_hz;
    if (hz <= 0.0f || hz >= max_hz) {
        return 0u;
    }
    return (uint32_t)(hz * (4294967296.0f / (float)sample_rate_hz));
}

static int32_t sample_table(const int16_t tbl[256], uint32_t phase)
{
    const uint32_t idx = phase >> 24;
    const uint32_t next = (idx + 1u) & 0xFFu;
    const int32_t frac = (int32_t)((phase >> 16) & 0xFFu);
    const int32_t a = (int32_t)tbl[idx];
    const int32_t b = (int32_t)tbl[next];
    return a + (((b - a) * frac) >> 8);
}

static int16_t soft_limit(int32_t x)
{
    const bool neg = (x < 0);
    const int32_t mag = neg ? -x : x;
    if (mag <= LIMIT_KNEE) {
        return (int16_t)x;
    }
    const int32_t excess = mag - LIMIT_KNEE;
    const int32_t comp = LIMIT_KNEE + (int32_t)(((int64_t)excess * (int64_t)LIMIT_HEADROOM) / (excess + 8192));
    return (int16_t)(neg ? -comp : comp);
}

static uint16_t ramp_linear(uint16_t env, bool target_on, uint16_t up_step, uint16_t down_step)
{
    if (target_on) {
        const uint32_t next = (uint32_t)env + (uint32_t)up_step;
        return (next >= ENV_MAX) ? (uint16_t)ENV_MAX : (uint16_t)next;
    }
    return (env <= down_step) ? 0u : (uint16_t)(env - down_step);
}

static uint16_t decay_toward(uint16_t val, uint16_t floor_val, uint32_t tau, uint32_t min_step)
{
    if (val <= floor_val) {
        return floor_val;
    }
    const uint32_t excess = (uint32_t)(val - floor_val);
    const uint32_t step = (excess / tau) + min_step;
    return (excess <= step) ? floor_val : (uint16_t)(val - step);
}

static void excite_string(sc_mix_voice_t *v, uint8_t vel)
{
    v->velocity = vel;
    v->held = true;
    v->pluck_env = (uint16_t)ENV_MAX;
    v->bright_env = (uint16_t)(((uint32_t)vel * (uint32_t)ENV_MAX) / 127u);
}

static float voice_tuned_hz(const sc_mix_t *m, uint8_t note, uint8_t lowest, size_t active_count)
{
    float hz;
    if (!m->just_intonation || active_count < 2u || note < lowest) {
        hz = sc_midi_note_freq_hz(note);
    } else {
        const unsigned diff = (unsigned)(note - lowest);
        const unsigned octaves = diff / 12u;
        const unsigned semi = diff % 12u;
        float ratio = 0.0f;
        switch (semi) {
        case 0: ratio = 1.0f; break;
        case 3: ratio = 6.0f / 5.0f; break;
        case 4: ratio = 5.0f / 4.0f; break;
        case 5: ratio = 4.0f / 3.0f; break;
        case 7: ratio = 3.0f / 2.0f; break;
        case 8: ratio = 8.0f / 5.0f; break;
        case 9: ratio = 5.0f / 3.0f; break;
        default: ratio = 0.0f; break;
        }
        hz = (ratio > 0.0f) ? (sc_midi_note_freq_hz(lowest) * ratio * (float)(1u << octaves))
                            : sc_midi_note_freq_hz(note);
    }
    for (int8_t s = m->octave_shift; s > 0; s--) {
        hz *= 2.0f;
    }
    for (int8_t s = m->octave_shift; s < 0; s++) {
        hz *= 0.5f;
    }
    return hz;
}

static void retune_voices(sc_mix_t *m)
{
    uint8_t lowest = 127u;
    size_t active = 0u;
    for (size_t i = 0; i < SC_MIX_MAX_VOICES; i++) {
        const sc_mix_voice_t *v = &m->voices[i];
        if (v->held) {
            if (v->note < lowest) {
                lowest = v->note;
            }
            active++;
        }
    }
    for (size_t i = 0; i < SC_MIX_MAX_VOICES; i++) {
        sc_mix_voice_t *v = &m->voices[i];
        if (v->held) {
            v->inc = freq_to_inc(voice_tuned_hz(m, v->note, lowest, active), m->sample_rate_hz);
        }
    }
}

void sc_mix_init(sc_mix_t *m, uint32_t sample_rate_hz)
{
    if (m == NULL) {
        return;
    }
    memset(m, 0, sizeof(*m));
    m->sample_rate_hz = (sample_rate_hz == 0u) ? SC_MIX_DEFAULT_SAMPLE_RATE : sample_rate_hz;
    m->volume = 100u;
    m->poly_gain = POLY_GAIN_UNITY;
    m->just_intonation = true;
    m->status_level = STATUS_LEVEL_MAX;
}

bool sc_mix_set_octave_shift(sc_mix_t *m, int octaves)
{
    if (m == NULL || octaves < -SC_MIX_MAX_OCTAVE_SHIFT || octaves > SC_MIX_MAX_OCTAVE_SHIFT) {
        return false;
    }
    m->octave_shift = (int8_t)octaves;
    retune_voices(m);
    return true;
}

void sc_mix_set_just_intonation(sc_mix_t *m, bool enable)
{
    if (m == NULL) {
        return;
    }
    m->just_intonation = enable;
    retune_voices(m);
}

void sc_mix_set_speaker_boost(sc_mix_t *m, bool enable)
{
    if (m == NULL) {
        return;
    }
    m->speaker_boost = enable;
}

void sc_mix_set_volume(sc_mix_t *m, uint8_t volume)
{
    if (m == NULL) {
        return;
    }
    m->volume = (volume > 127u) ? 127u : volume;
}

void sc_mix_set_muted(sc_mix_t *m, bool muted)
{
    if (m == NULL) {
        return;
    }
    m->muted = muted;
}

void sc_mix_note_on(sc_mix_t *m, uint8_t note, uint8_t velocity)
{
    if (m == NULL || note > 127u) {
        return;
    }
    if (velocity == 0u) {
        sc_mix_note_off(m, note);
        return;
    }
    const uint8_t vel = (velocity > 127u) ? 127u : velocity;

    for (size_t i = 0; i < SC_MIX_MAX_VOICES; i++) {
        sc_mix_voice_t *v = &m->voices[i];
        if ((v->held || v->env > 0u) && v->note == note) {
            excite_string(v, vel);
            retune_voices(m);
            return;
        }
    }

    size_t slot = 0u;
    uint32_t best_score = UINT32_MAX;
    for (size_t i = 0; i < SC_MIX_MAX_VOICES; i++) {
        const sc_mix_voice_t *v = &m->voices[i];
        const uint32_t score = (v->held ? 0x10000u : 0u) + (uint32_t)v->env;
        if (score < best_score) {
            best_score = score;
            slot = i;
        }
    }

    sc_mix_voice_t *v = &m->voices[slot];
    v->note = note;
    excite_string(v, vel);
    if (v->env == 0u) {
        v->phase = 0u;
    }
    retune_voices(m);
}

void sc_mix_note_off(sc_mix_t *m, uint8_t note)
{
    if (m == NULL) {
        return;
    }
    bool released = false;
    for (size_t i = 0; i < SC_MIX_MAX_VOICES; i++) {
        if (m->voices[i].held && m->voices[i].note == note) {
            m->voices[i].held = false;
            released = true;
        }
    }
    if (released) {
        retune_voices(m);
    }
}

void sc_mix_all_notes_off(sc_mix_t *m)
{
    if (m == NULL) {
        return;
    }
    for (size_t i = 0; i < SC_MIX_MAX_VOICES; i++) {
        m->voices[i].held = false;
    }
}

void sc_mix_set_status_tone_level(sc_mix_t *m, uint16_t hz, uint8_t level)
{
    if (m == NULL) {
        return;
    }
    m->status_hz = hz;
    if (hz > 0u) {
        uint8_t clamped = (level > STATUS_LEVEL_MAX) ? STATUS_LEVEL_MAX : level;
        if (clamped < STATUS_LEVEL_MIN) {
            clamped = STATUS_LEVEL_MIN;
        }
        m->status_level = clamped;
        m->status_inc = freq_to_inc((float)hz, m->sample_rate_hz);
        if (m->status_env == 0u) {
            m->status_phase = 0u;
        }
    }
}

void sc_mix_set_status_tone(sc_mix_t *m, uint16_t hz)
{
    sc_mix_set_status_tone_level(m, hz, STATUS_LEVEL_MAX);
}

uint16_t sc_mix_volume_feedback_hz(uint8_t volume, uint8_t min_vol, uint8_t max_vol)
{
    if (min_vol >= max_vol) {
        return 880u;
    }
    uint8_t v = volume;
    if (v < min_vol) {
        v = min_vol;
    } else if (v > max_vol) {
        v = max_vol;
    }
    const uint32_t span = (uint32_t)(max_vol - min_vol);
    const uint32_t pos = (uint32_t)(v - min_vol);
    return (uint16_t)(VOL_FB_MIN_HZ + ((VOL_FB_MAX_HZ - VOL_FB_MIN_HZ) * pos) / span);
}

size_t sc_mix_active_count(const sc_mix_t *m)
{
    if (m == NULL) {
        return 0u;
    }
    size_t count = 0u;
    for (size_t i = 0; i < SC_MIX_MAX_VOICES; i++) {
        if (m->voices[i].held) {
            count++;
        }
    }
    return count;
}

bool sc_mix_is_active(const sc_mix_t *m)
{
    if (m == NULL) {
        return false;
    }
    if (m->status_hz > 0u || m->status_env > 0u) {
        return true;
    }
    const bool audible_music = !m->muted && m->volume > 0u;
    for (size_t i = 0; i < SC_MIX_MAX_VOICES; i++) {
        if (m->voices[i].env > 0u || (audible_music && m->voices[i].held)) {
            return true;
        }
    }
    return false;
}

void sc_mix_render(sc_mix_t *m, int16_t *out, size_t frames)
{
    if (m == NULL || out == NULL || frames == 0u) {
        return;
    }
    const uint32_t atk_den = rate_div(m->sample_rate_hz, 140u);  /* ~7.1 ms silky pick attack */
    const uint32_t mute_den = rate_div(m->sample_rate_hz, 50u);  /* ~20 ms clean fade when muted */
    const uint32_t rel_tau = rate_div(m->sample_rate_hz, 14u);   /* ~71 ms exponential acoustic tail (~165 ms total) */
    const uint32_t rel_floor = (ENV_MAX / rel_tau) / 4u + 1u;    /* guarantees clean arrival at exact 0 */
    const uint32_t bright_tau = rate_div(m->sample_rate_hz, 9u); /* ~111 ms plucked-string harmonic damping */
    const uint32_t pluck_tau = rate_div(m->sample_rate_hz, 3u);  /* ~333 ms natural string amplitude decay */
    const uint16_t attack_step = (uint16_t)(ENV_MAX / atk_den);
    const uint16_t mute_step = (uint16_t)(ENV_MAX / mute_den);
    const uint16_t status_step = (attack_step <= ENV_MAX / 2u) ? (uint16_t)(attack_step * 2u) : (uint16_t)ENV_MAX;
    const int32_t gain_num = m->speaker_boost ? GAIN_SPEAKER : GAIN_NORMAL;
    const int32_t status_amp = m->speaker_boost ? STATUS_AMP_SPEAKER : STATUS_AMP_NORMAL;
    const bool music_enabled = !m->muted && m->volume > 0u;

    for (size_t i = 0; i < frames; i++) {
        if (m->status_hz > 0u || m->status_env > 0u) {
            m->status_env = ramp_linear(m->status_env, m->status_hz > 0u, status_step, status_step);
            const int32_t w = sample_table(k_wave_body, m->status_phase);
            m->status_phase += m->status_inc;
            const int32_t scaled_amp = (status_amp * (int32_t)m->status_level) / (int32_t)STATUS_LEVEL_MAX;
            const int32_t s = (int32_t)(((int64_t)w * (int64_t)m->status_env * (int64_t)scaled_amp) >> 30);
            out[i] = soft_limit(s);
            for (size_t v = 0; v < SC_MIX_MAX_VOICES; v++) {
                if (m->voices[v].env > 0u) {
                    m->voices[v].env = ramp_linear(m->voices[v].env, false, attack_step, mute_step);
                }
            }
            continue;
        }

        int32_t acc = 0;
        size_t sounding = 0u;
        for (size_t v = 0; v < SC_MIX_MAX_VOICES; v++) {
            sc_mix_voice_t *voice = &m->voices[v];
            const bool want_on = music_enabled && voice->held;
            if (!want_on && voice->env == 0u) {
                continue;
            }
            sounding++;
            if (want_on) {
                voice->env = ramp_linear(voice->env, true, attack_step, mute_step);
                voice->pluck_env = decay_toward(voice->pluck_env, (uint16_t)PLUCK_SUSTAIN, pluck_tau, 1u);
            } else if (m->muted) {
                voice->env = ramp_linear(voice->env, false, attack_step, mute_step);
            } else {
                voice->env = decay_toward(voice->env, 0u, rel_tau, rel_floor);
            }
            voice->bright_env = decay_toward(voice->bright_env, 0u, bright_tau, 1u);

            const int32_t body = sample_table(k_wave_body, voice->phase);
            const int32_t pluck = sample_table(k_wave_pluck, voice->phase);
            const int32_t w = body + (((pluck - body) * (int32_t)voice->bright_env) >> 15);
            voice->phase += voice->inc;
            const int32_t shaped_env = (int32_t)(((uint32_t)voice->env * (uint32_t)voice->pluck_env) >> 15);
            const int32_t env_s = (w * shaped_env) >> 15;
            acc += (env_s * (int32_t)voice->velocity) / 127;
        }
        const uint16_t target_poly = k_poly_scale[sounding];
        if (m->poly_gain < target_poly) {
            m->poly_gain++;
        } else if (m->poly_gain > target_poly) {
            m->poly_gain--;
        }
        const int32_t scaled =
            (int32_t)(((int64_t)acc * (int64_t)m->volume * (int64_t)gain_num * (int64_t)m->poly_gain) /
                      (int64_t)(127 * 256 * 256));
        out[i] = soft_limit(scaled);
    }
}
