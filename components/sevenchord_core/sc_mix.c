#include "sc_mix.h"

#include <string.h>

#include "sevenchord_core.h"

/*
 * Warm 256-sample single-cycle wavetable:
 *   0.72*sin(x) + 0.20*sin(2x) + 0.08*sin(3x), peak-normalized to +/-32767, sum = 0.
 * Gentle 2nd and 3rd harmonics give simultaneous chords clear pitch definition on small
 * passive buzzers as well as warmth on an 8-ohm speaker, without square-wave harshness.
 */
static const int16_t k_wave[256] = {
    0,      1368,   2734,   4094,   5446,   6788,   8116,   9428,   10721,  11994,  13243,  14467,  15663,  16830,
    17964,  19064,  20129,  21157,  22146,  23095,  24003,  24868,  25689,  26466,  27198,  27885,  28526,  29120,
    29668,  30170,  30625,  31035,  31399,  31718,  31993,  32225,  32414,  32562,  32669,  32737,  32767,  32761,
    32719,  32644,  32537,  32400,  32234,  32041,  31822,  31580,  31316,  31032,  30730,  30410,  30076,  29729,
    29369,  29000,  28621,  28236,  27844,  27448,  27049,  26647,  26245,  25843,  25441,  25041,  24644,  24250,
    23860,  23474,  23092,  22715,  22344,  21978,  21617,  21261,  20910,  20564,  20223,  19887,  19554,  19225,
    18898,  18575,  18253,  17932,  17612,  17293,  16972,  16650,  16326,  15999,  15669,  15335,  14996,  14652,
    14301,  13944,  13580,  13209,  12829,  12441,  12044,  11638,  11223,  10798,  10364,  9920,   9466,   9003,
    8531,   8049,   7558,   7058,   6550,   6034,   5511,   4981,   4444,   3902,   3354,   2802,   2246,   1687,
    1126,   564,    0,      -564,   -1126,  -1687,  -2246,  -2802,  -3354,  -3902,  -4444,  -4981,  -5511,  -6034,
    -6550,  -7058,  -7558,  -8049,  -8531,  -9003,  -9466,  -9920,  -10364, -10798, -11223, -11638, -12044, -12441,
    -12829, -13209, -13580, -13944, -14301, -14652, -14996, -15335, -15669, -15999, -16326, -16650, -16972, -17293,
    -17612, -17932, -18253, -18575, -18898, -19225, -19554, -19887, -20223, -20564, -20910, -21261, -21617, -21978,
    -22344, -22715, -23092, -23474, -23860, -24250, -24644, -25041, -25441, -25843, -26245, -26647, -27049, -27448,
    -27844, -28236, -28621, -29000, -29369, -29729, -30076, -30410, -30730, -31032, -31316, -31580, -31822, -32041,
    -32234, -32400, -32537, -32644, -32719, -32761, -32767, -32737, -32669, -32562, -32414, -32225, -31993, -31718,
    -31399, -31035, -30625, -30170, -29668, -29120, -28526, -27885, -27198, -26466, -25689, -24868, -24003, -23095,
    -22146, -21157, -20129, -19064, -17964, -16830, -15663, -14467, -13243, -11994, -10721, -9428,  -8116,  -6788,
    -5446,  -4094,  -2734,  -1368,
};

#define ENV_MAX 32767u
#define GAIN_NORMAL 105
#define GAIN_SPEAKER 175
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

static uint32_t freq_to_inc(float hz, uint32_t sample_rate_hz)
{
    const float max_hz = 0.45f * (float)sample_rate_hz;
    if (hz <= 0.0f || hz >= max_hz) {
        return 0u;
    }
    return (uint32_t)(hz * (4294967296.0f / (float)sample_rate_hz));
}

static int32_t sample_wave(uint32_t phase)
{
    const uint32_t idx = phase >> 24;
    const uint32_t next = (idx + 1u) & 0xFFu;
    const int32_t frac = (int32_t)((phase >> 16) & 0xFFu);
    const int32_t a = (int32_t)k_wave[idx];
    const int32_t b = (int32_t)k_wave[next];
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

static uint16_t ramp_env(uint16_t env, bool target_on, uint16_t attack_step, uint16_t release_step)
{
    if (target_on) {
        const uint32_t next = (uint32_t)env + (uint32_t)attack_step;
        return (next >= ENV_MAX) ? (uint16_t)ENV_MAX : (uint16_t)next;
    }
    return (env <= release_step) ? 0u : (uint16_t)(env - release_step);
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
            v->held = true;
            v->velocity = vel;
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
    v->velocity = vel;
    v->held = true;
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
    const uint32_t atk_den = (m->sample_rate_hz >= 250u) ? (m->sample_rate_hz / 250u) : 1u;
    const uint32_t rel_den = (m->sample_rate_hz >= 80u) ? (m->sample_rate_hz / 80u) : 1u;
    const uint16_t attack_step = (uint16_t)(ENV_MAX / atk_den);
    const uint16_t release_step = (uint16_t)(ENV_MAX / rel_den);
    const uint16_t status_step = (attack_step <= ENV_MAX / 2u) ? (uint16_t)(attack_step * 2u) : (uint16_t)ENV_MAX;
    const int32_t gain_num = m->speaker_boost ? GAIN_SPEAKER : GAIN_NORMAL;
    const int32_t status_amp = m->speaker_boost ? STATUS_AMP_SPEAKER : STATUS_AMP_NORMAL;
    const bool music_enabled = !m->muted && m->volume > 0u;

    for (size_t i = 0; i < frames; i++) {
        if (m->status_hz > 0u || m->status_env > 0u) {
            m->status_env = ramp_env(m->status_env, m->status_hz > 0u, status_step, status_step);
            const int32_t w = sample_wave(m->status_phase);
            m->status_phase += m->status_inc;
            const int32_t scaled_amp = (status_amp * (int32_t)m->status_level) / (int32_t)STATUS_LEVEL_MAX;
            const int32_t s = (int32_t)(((int64_t)w * (int64_t)m->status_env * (int64_t)scaled_amp) >> 30);
            out[i] = soft_limit(s);
            for (size_t v = 0; v < SC_MIX_MAX_VOICES; v++) {
                if (m->voices[v].env > 0u) {
                    m->voices[v].env = ramp_env(m->voices[v].env, false, attack_step, release_step);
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
            voice->env = ramp_env(voice->env, want_on, attack_step, release_step);
            const int32_t w = sample_wave(voice->phase);
            voice->phase += voice->inc;
            const int32_t env_s = (w * (int32_t)voice->env) >> 15;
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
