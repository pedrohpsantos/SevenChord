#include "sc_mix.h"

#include <string.h>

#include "sevenchord_core.h"

/*
 * Dual 256-sample zero-DC wavetables for warm nylon-string acoustic guitar synthesis:
 *   - k_wave_body:  0.88*sin(x) + 0.10*sin(2x) + 0.02*sin(3x)
 *                   Velvety wooden acoustic resonance after the finger/pick brush fades.
 *   - k_wave_pluck: 0.56*sin(x) + 0.25*sin(2x) + 0.12*sin(3x) + 0.05*sin(4x) + 0.02*sin(5x)
 *                   Warm nylon-string onset harmonics (no harsh 6th-harmonic sheen).
 * Both tables are peak-normalized to +/-32767 and strictly odd-symmetric (sum = 0).
 */
static const int16_t k_wave_body[256] = {
    0,      1035,   2068,   3099,   4126,   5149,   6166,   7175,   8176,   9168,   10149,  11118,  12074,  13017,
    13946,  14858,  15754,  16632,  17492,  18333,  19154,  19954,  20733,  21490,  22225,  22936,  23624,  24288,
    24927,  25542,  26132,  26697,  27236,  27749,  28237,  28699,  29135,  29546,  29930,  30290,  30623,  30931,
    31215,  31473,  31707,  31916,  32101,  32263,  32402,  32517,  32610,  32682,  32731,  32759,  32767,  32754,
    32722,  32670,  32600,  32511,  32404,  32280,  32139,  31981,  31807,  31618,  31414,  31194,  30961,  30713,
    30452,  30178,  29891,  29592,  29280,  28957,  28621,  28275,  27918,  27550,  27171,  26782,  26383,  25975,
    25556,  25128,  24691,  24245,  23789,  23325,  22852,  22370,  21880,  21382,  20876,  20361,  19839,  19309,
    18771,  18225,  17673,  17113,  16545,  15971,  15391,  14803,  14210,  13610,  13003,  12392,  11774,  11151,
    10523,  9890,   9253,   8611,   7965,   7315,   6662,   6005,   5345,   4683,   4018,   3352,   2683,   2014,
    1343,   672,    0,      -672,   -1343,  -2014,  -2683,  -3352,  -4018,  -4683,  -5345,  -6005,  -6662,  -7315,
    -7965,  -8611,  -9253,  -9890,  -10523, -11151, -11774, -12392, -13003, -13610, -14210, -14803, -15391, -15971,
    -16545, -17113, -17673, -18225, -18771, -19309, -19839, -20361, -20876, -21382, -21880, -22370, -22852, -23325,
    -23789, -24245, -24691, -25128, -25556, -25975, -26383, -26782, -27171, -27550, -27918, -28275, -28621, -28957,
    -29280, -29592, -29891, -30178, -30452, -30713, -30961, -31194, -31414, -31618, -31807, -31981, -32139, -32280,
    -32404, -32511, -32600, -32670, -32722, -32754, -32767, -32759, -32731, -32682, -32610, -32517, -32402, -32263,
    -32101, -31916, -31707, -31473, -31215, -30931, -30623, -30290, -29930, -29546, -29135, -28699, -28237, -27749,
    -27236, -26697, -26132, -25542, -24927, -24288, -23624, -22936, -22225, -21490, -20733, -19954, -19154, -18333,
    -17492, -16632, -15754, -14858, -13946, -13017, -12074, -11118, -10149, -9168,  -8176,  -7175,  -6166,  -5149,
    -4126,  -3099,  -2068,  -1035,
};

static const int16_t k_wave_pluck[256] = {
    0,      1918,   3828,   5722,   7594,   9435,   11239,  12999,  14708,  16361,  17951,  19473,  20924,  22298,
    23592,  24803,  25929,  26968,  27918,  28780,  29553,  30238,  30835,  31347,  31775,  32122,  32392,  32587,
    32710,  32767,  32761,  32696,  32577,  32409,  32196,  31943,  31654,  31334,  30987,  30617,  30229,  29826,
    29412,  28989,  28561,  28130,  27699,  27270,  26845,  26424,  26009,  25602,  25201,  24809,  24424,  24047,
    23677,  23315,  22958,  22607,  22262,  21920,  21581,  21245,  20909,  20575,  20240,  19904,  19567,  19228,
    18886,  18541,  18194,  17843,  17490,  17133,  16774,  16413,  16049,  15685,  15319,  14954,  14589,  14225,
    13863,  13503,  13147,  12794,  12446,  12102,  11763,  11430,  11103,  10781,  10465,  10154,  9850,   9550,
    9256,   8966,   8680,   8397,   8117,   7840,   7563,   7287,   7011,   6735,   6456,   6175,   5891,   5604,
    5312,   5016,   4715,   4409,   4097,   3780,   3458,   3130,   2797,   2459,   2116,   1770,   1420,   1068,
    713,    357,    0,      -357,   -713,   -1068,  -1420,  -1770,  -2116,  -2459,  -2797,  -3130,  -3458,  -3780,
    -4097,  -4409,  -4715,  -5016,  -5312,  -5604,  -5891,  -6175,  -6456,  -6735,  -7011,  -7287,  -7563,  -7840,
    -8117,  -8397,  -8680,  -8966,  -9256,  -9550,  -9850,  -10154, -10465, -10781, -11103, -11430, -11763, -12102,
    -12446, -12794, -13147, -13503, -13863, -14225, -14589, -14954, -15319, -15685, -16049, -16413, -16774, -17133,
    -17490, -17843, -18194, -18541, -18886, -19228, -19567, -19904, -20240, -20575, -20909, -21245, -21581, -21920,
    -22262, -22607, -22958, -23315, -23677, -24047, -24424, -24809, -25201, -25602, -26009, -26424, -26845, -27270,
    -27699, -28130, -28561, -28989, -29412, -29826, -30229, -30617, -30987, -31334, -31654, -31943, -32196, -32409,
    -32577, -32696, -32761, -32767, -32710, -32587, -32392, -32122, -31775, -31347, -30835, -30238, -29553, -28780,
    -27918, -26968, -25929, -24803, -23592, -22298, -20924, -19473, -17951, -16361, -14708, -12999, -11239, -9435,
    -7594,  -5722,  -3828,  -1918,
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
    const uint32_t atk_den = rate_div(m->sample_rate_hz, 90u);  /* ~11.1 ms silky thumb/nylon attack */
    const uint32_t mute_den = rate_div(m->sample_rate_hz, 50u); /* ~20 ms clean fade when muted */
    const uint32_t rel_tau = rate_div(m->sample_rate_hz, 10u);  /* ~100 ms exponential acoustic tail (~215 ms total) */
    const uint32_t rel_floor = (ENV_MAX / rel_tau) / 8u + 1u;   /* guarantees clean arrival at exact 0 */
    const uint32_t bright_tau = rate_div(m->sample_rate_hz, 11u); /* ~91 ms warm nylon harmonic settle */
    const uint32_t pluck_tau = rate_div(m->sample_rate_hz, 3u);   /* ~333 ms natural string amplitude decay */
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
