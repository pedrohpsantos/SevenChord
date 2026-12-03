#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "sc_mix.h"
#include "sevenchord_core.h"

static int failures = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                     \
        }                                                                   \
    } while (0)

/* Hann-windowed single-bin Goertzel magnitude at target frequency (Hz), normalised by sample count. */
static double goertzel_mag(const int16_t *buf, size_t n, uint32_t fs, double target_hz)
{
    const double pi = 3.14159265358979323846;
    const double omega = 2.0 * pi * target_hz / (double)fs;
    const double coeff = 2.0 * cos(omega);
    double s1 = 0.0;
    double s2 = 0.0;
    for (size_t i = 0; i < n; i++) {
        const double win = 0.5 * (1.0 - cos(2.0 * pi * (double)i / (double)n));
        const double s0 = (double)buf[i] * win + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    const double power = s1 * s1 + s2 * s2 - coeff * s1 * s2;
    return 2.0 * sqrt(power > 0.0 ? power : 0.0) / (double)n;
}

static double rms_of(const int16_t *buf, size_t n)
{
    double sum = 0.0;
    for (size_t i = 0; i < n; i++) {
        const double v = (double)buf[i];
        sum += v * v;
    }
    return sqrt(sum / (double)n);
}

static void test_simultaneous_major_and_minor_chords(void)
{
    sc_mix_t m;
    sc_mix_init(&m, 32000u);
    CHECK(sc_mix_set_octave_shift(&m, 1));
    CHECK(!sc_mix_is_active(&m));

    /* C major triad: C4 (60), E4 (64), G4 (67), shifted +1 octave -> C5, E5, G5 in just intonation. */
    sc_mix_note_on(&m, 60u, 100u);
    sc_mix_note_on(&m, 64u, 100u);
    sc_mix_note_on(&m, 67u, 100u);
    CHECK(sc_mix_active_count(&m) == 3u);
    CHECK(sc_mix_is_active(&m));

    /* Warm up past 7 ms attack, then capture 4096 samples (~128 ms) of steady state. */
    int16_t warmup[512];
    sc_mix_render(&m, warmup, 512u);
    int16_t buf[4096];
    sc_mix_render(&m, buf, 4096u);

    const double f_c5 = (double)sc_midi_note_freq_hz(60u) * 2.0;
    const double f_e5_ji = f_c5 * 5.0 / 4.0;
    const double f_g5_ji = f_c5 * 3.0 / 2.0;
    const double f_off = f_c5 * 1.12246; /* D5: not in C major */

    const double mag_c = goertzel_mag(buf, 4096u, 32000u, f_c5);
    const double mag_e = goertzel_mag(buf, 4096u, 32000u, f_e5_ji);
    const double mag_g = goertzel_mag(buf, 4096u, 32000u, f_g5_ji);
    const double mag_d = goertzel_mag(buf, 4096u, 32000u, f_off);

    /* All three chord tones must sound simultaneously at strong, comparable levels. */
    CHECK(mag_c > 1500.0);
    CHECK(mag_e > 1500.0);
    CHECK(mag_g > 1500.0);
    CHECK(mag_c > 10.0 * mag_d);
    CHECK(mag_e > 10.0 * mag_d);
    CHECK(mag_g > 10.0 * mag_d);

    /* Switch to C minor (60, 63, 67) and verify Eb5 (6:5) replaces E5 after smooth ~215 ms tail. */
    sc_mix_note_off(&m, 64u);
    sc_mix_note_on(&m, 63u, 100u);
    static int16_t settle[8192];
    sc_mix_render(&m, settle, 8192u);
    sc_mix_render(&m, buf, 4096u);
    const double f_eb5_ji = f_c5 * 6.0 / 5.0;
    CHECK(goertzel_mag(buf, 4096u, 32000u, f_eb5_ji) > 1500.0);
    CHECK(goertzel_mag(buf, 4096u, 32000u, f_e5_ji) < 200.0);

    /* Legato chord transition C minor -> D major without waiting for release tail:
     * releasing C must never pull D major's fifth (A5) down to 5:3 of C5 (-17.59 cents).
     * 16384 samples at 32 kHz (df = 1.95 Hz) resolves the 8.9 Hz gap well past the Hann main lobe. */
    sc_mix_note_off(&m, 60u);
    sc_mix_note_off(&m, 63u);
    sc_mix_note_off(&m, 67u);
    sc_mix_note_on(&m, 62u, 100u);
    sc_mix_note_on(&m, 66u, 100u);
    sc_mix_note_on(&m, 69u, 100u);
    sc_mix_render(&m, settle, 8192u);
    static int16_t long_buf[16384];
    sc_mix_render(&m, long_buf, 16384u);
    const double f_d5 = (double)sc_midi_note_freq_hz(62u) * 2.0;
    const double f_fs5_ji = f_d5 * 5.0 / 4.0;
    const double f_a5_ji = f_d5 * 3.0 / 2.0;
    const double f_a5_buggy = f_c5 * 5.0 / 3.0; /* 872.09 Hz (-17.59 cents) if release tail polluted lowest */
    const double mag_d5 = goertzel_mag(long_buf, 16384u, 32000u, f_d5);
    const double mag_fs5 = goertzel_mag(long_buf, 16384u, 32000u, f_fs5_ji);
    const double mag_a5_ji = goertzel_mag(long_buf, 16384u, 32000u, f_a5_ji);
    const double mag_a5_bug = goertzel_mag(long_buf, 16384u, 32000u, f_a5_buggy);
    CHECK(mag_d5 > 1500.0 && mag_fs5 > 1500.0 && mag_a5_ji > 1500.0);
    CHECK(mag_a5_ji > 10.0 * mag_a5_bug);
}

static void test_six_string_polyphony_and_soft_limiter(void)
{
    sc_mix_t m;
    sc_mix_init(&m, 0u); /* default 32 kHz */
    sc_mix_set_speaker_boost(&m, true);
    sc_mix_set_volume(&m, 127u);

    uint8_t strings[SC_CHORD_STRING_COUNT];
    CHECK(sc_chord_strings(SC_CHORD_C, strings) == SC_OK);
    for (size_t i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        sc_mix_note_on(&m, strings[i], 127u);
    }
    CHECK(sc_mix_active_count(&m) == SC_CHORD_STRING_COUNT);

    int16_t buf[2048];
    sc_mix_render(&m, buf, 2048u);
    int32_t peak = 0;
    for (size_t i = 0; i < 2048u; i++) {
        const int32_t a = buf[i] < 0 ? -(int32_t)buf[i] : (int32_t)buf[i];
        if (a > peak) {
            peak = a;
        }
    }
    /* High output under speaker boost, strictly bounded without overflow/wraparound,
     * and equal-power headroom keeps 6-voice intermodulation distortion (E-C) well below 6%. */
    CHECK(peak > 24000);
    CHECK(peak <= 32767);
    int16_t steady[4096];
    sc_mix_render(&m, steady, 4096u);
    const double f_c4 = (double)sc_midi_note_freq_hz(60u);
    const double f_imd_ec = f_c4 * 0.25; /* f_E(5:4) - f_C(1:1) */
    const double mag_c4 = goertzel_mag(steady, 4096u, 32000u, f_c4);
    const double mag_imd = goertzel_mag(steady, 4096u, 32000u, f_imd_ec);
    CHECK(mag_c4 > 1000.0);
    CHECK(mag_imd < mag_c4 * 0.06);

    /* 7th note steals a slot cleanly without overflowing SC_MIX_MAX_VOICES. */
    sc_mix_note_on(&m, 74u, 100u);
    CHECK(sc_mix_active_count(&m) == SC_MIX_MAX_VOICES);

    /* Retriggering an already held note keeps the same slot count. */
    sc_mix_note_on(&m, 74u, 120u);
    CHECK(sc_mix_active_count(&m) == SC_MIX_MAX_VOICES);
}

static void test_release_mute_volume_and_status_override(void)
{
    sc_mix_t m;
    sc_mix_init(&m, 32000u);
    sc_mix_set_just_intonation(&m, false);
    CHECK(sc_mix_set_octave_shift(&m, -1));
    CHECK(sc_mix_set_octave_shift(&m, 0));

    /* Test all remaining just-intonation intervals (4th, m6, M6, default semitone). */
    sc_mix_set_just_intonation(&m, true);
    sc_mix_note_on(&m, 60u, 100u);
    sc_mix_note_on(&m, 65u, 100u); /* 4:3 */
    sc_mix_note_on(&m, 68u, 100u); /* 8:5 */
    sc_mix_note_on(&m, 69u, 100u); /* 5:3 */
    sc_mix_note_on(&m, 61u, 100u); /* default 12-TET */
    sc_mix_note_on(&m, 58u, 100u); /* new lowest */
    int16_t buf[512];
    sc_mix_render(&m, buf, 512u);
    CHECK(rms_of(buf, 512u) > 500.0);

    /* Velocity 0 releases a note; all_notes_off glides smoothly (~215 ms acoustic tail) to silence. */
    sc_mix_note_on(&m, 60u, 0u);
    sc_mix_all_notes_off(&m);
    CHECK(sc_mix_active_count(&m) == 0u);
    for (int k = 0; k < 2; k++) {
        sc_mix_render(&m, buf, 512u);
    }
    CHECK(sc_mix_is_active(&m));
    CHECK(rms_of(buf, 512u) > 100.0);
    for (int k = 0; k < 18; k++) {
        sc_mix_render(&m, buf, 512u);
    }
    CHECK(!sc_mix_is_active(&m));
    CHECK(rms_of(buf, 512u) == 0.0);

    /* Volume scaling: boost > normal > low volume > 0. */
    sc_mix_note_on(&m, 69u, 100u);
    sc_mix_render(&m, buf, 512u);
    sc_mix_render(&m, buf, 512u);
    const double rms_normal = rms_of(buf, 512u);

    sc_mix_set_speaker_boost(&m, true);
    sc_mix_render(&m, buf, 512u);
    const double rms_boost = rms_of(buf, 512u);
    CHECK(rms_boost > rms_normal * 1.5);

    sc_mix_set_speaker_boost(&m, false);
    sc_mix_set_volume(&m, 200u); /* clamped to 127 */
    sc_mix_set_volume(&m, 20u);
    sc_mix_render(&m, buf, 512u);
    CHECK(rms_of(buf, 512u) < rms_normal * 0.4);

    /* Mute silences music while keeping status tone audible. */
    sc_mix_set_volume(&m, 100u);
    sc_mix_set_muted(&m, true);
    for (int k = 0; k < 4; k++) {
        sc_mix_render(&m, buf, 512u);
    }
    CHECK(!sc_mix_is_active(&m));

    /* Status tone overrides music even while muted. */
    sc_mix_set_status_tone(&m, 1000u);
    CHECK(sc_mix_is_active(&m));
    sc_mix_render(&m, buf, 512u);
    sc_mix_render(&m, buf, 512u);
    CHECK(goertzel_mag(buf, 512u, 32000u, 1000.0) > 1500.0);
    const double status_rms_full = rms_of(buf, 512u);

    /* Proportional status level: lower level produces audibly quieter feedback; 0 keeps soft floor. */
    sc_mix_set_status_tone_level(&m, 1000u, 32u);
    sc_mix_render(&m, buf, 512u);
    const double status_rms_low = rms_of(buf, 512u);
    CHECK(status_rms_low > 100.0);
    CHECK(status_rms_full > status_rms_low * 3.0);

    sc_mix_set_status_tone_level(&m, 440u, 0u);
    sc_mix_render(&m, buf, 512u);
    CHECK(rms_of(buf, 512u) > 50.0);

    sc_mix_set_status_tone_level(&m, 1568u, 200u); /* clamped to 127 */
    sc_mix_render(&m, buf, 512u);
    CHECK(rms_of(buf, 512u) > status_rms_low * 3.0);

    /* Volume feedback pitch mapping: strictly monotonic across [min, max] plus edge cases. */
    CHECK(sc_mix_volume_feedback_hz(0u, 0u, 112u) == 440u);
    CHECK(sc_mix_volume_feedback_hz(112u, 0u, 112u) == 1568u);
    CHECK(sc_mix_volume_feedback_hz(56u, 0u, 112u) > 440u);
    CHECK(sc_mix_volume_feedback_hz(56u, 0u, 112u) < 1568u);
    CHECK(sc_mix_volume_feedback_hz(5u, 10u, 100u) == 440u);
    CHECK(sc_mix_volume_feedback_hz(120u, 10u, 100u) == 1568u);
    CHECK(sc_mix_volume_feedback_hz(50u, 50u, 50u) == 880u);

    /* Status tone while unmuted music is ringing fades music cleanly. */
    sc_mix_set_muted(&m, false);
    sc_mix_set_status_tone(&m, 0u);
    sc_mix_render(&m, buf, 512u);
    sc_mix_render(&m, buf, 512u);
    sc_mix_set_status_tone(&m, 880u);
    sc_mix_render(&m, buf, 512u);
    sc_mix_set_status_tone(&m, 0u);
    sc_mix_render(&m, buf, 512u);
    CHECK(sc_mix_is_active(&m));
}

static void test_defensive_edges(void)
{
    sc_mix_init(NULL, 32000u);
    CHECK(!sc_mix_set_octave_shift(NULL, 0));
    sc_mix_set_just_intonation(NULL, true);
    sc_mix_set_speaker_boost(NULL, true);
    sc_mix_set_volume(NULL, 50u);
    sc_mix_set_muted(NULL, true);
    sc_mix_note_on(NULL, 60u, 100u);
    sc_mix_note_off(NULL, 60u);
    sc_mix_all_notes_off(NULL);
    sc_mix_set_status_tone(NULL, 440u);
    sc_mix_set_status_tone_level(NULL, 440u, 64u);
    CHECK(sc_mix_active_count(NULL) == 0u);
    CHECK(!sc_mix_is_active(NULL));
    int16_t buf[8];
    sc_mix_render(NULL, buf, 8u);

    sc_mix_t m;
    sc_mix_init(&m, 100u); /* low sample rate exercises denominator floor and Nyquist clamp */
    CHECK(!sc_mix_set_octave_shift(&m, 3));
    CHECK(!sc_mix_set_octave_shift(&m, -3));
    sc_mix_note_on(&m, 128u, 100u); /* invalid note ignored */
    sc_mix_note_on(&m, 127u, 200u); /* above Nyquist at 100 Hz -> inc=0, velocity clamped */
    sc_mix_note_off(&m, 40u);       /* unknown note ignored */
    sc_mix_render(&m, NULL, 8u);
    sc_mix_render(&m, buf, 0u);
    sc_mix_render(&m, buf, 8u);
    /* Slot stealing when all voices have different envelopes. */
    sc_mix_init(&m, 32000u);
    for (uint8_t n = 60u; n < 66u; n++) {
        sc_mix_note_on(&m, n, 100u);
        sc_mix_render(&m, buf, 8u);
    }
    sc_mix_note_off(&m, 63u);
    sc_mix_render(&m, buf, 8u);
    sc_mix_note_on(&m, 72u, 100u);
    CHECK(sc_mix_active_count(&m) == 6u);
}

static void test_plucked_string_timbre_and_decay(void)
{
    sc_mix_t m;
    sc_mix_init(&m, 32000u);
    sc_mix_set_just_intonation(&m, false);
    sc_mix_note_on(&m, 60u, 112u); /* C4 = 261.63 Hz */

    int16_t warmup[512];
    sc_mix_render(&m, warmup, 512u); /* 16 ms: past 11 ms silky nylon attack */
    int16_t early[1024];
    sc_mix_render(&m, early, 1024u); /* 8..40 ms: bright string transient */

    /* Let string settle ~600 ms into warm wooden sustain body. */
    int16_t skip[2048];
    for (int k = 0; k < 10; k++) {
        sc_mix_render(&m, skip, 2048u);
    }
    int16_t late[1024];
    sc_mix_render(&m, late, 1024u);

    const double f1 = (double)sc_midi_note_freq_hz(60u);
    const double early_h1 = goertzel_mag(early, 1024u, 32000u, f1);
    const double early_h3 = goertzel_mag(early, 1024u, 32000u, f1 * 3.0);
    const double late_h1 = goertzel_mag(late, 1024u, 32000u, f1);
    const double late_h3 = goertzel_mag(late, 1024u, 32000u, f1 * 3.0);

    /* Bright pluck decays into warm body (3rd-harmonic ratio drops sharply), and amplitude
     * relaxes naturally from pluck peak to singing sustain while staying clearly audible. */
    CHECK(early_h1 > 1000.0 && late_h1 > 1000.0);
    CHECK((early_h3 / early_h1) > 2.0 * (late_h3 / late_h1));
    CHECK(rms_of(early, 1024u) > rms_of(late, 1024u) * 1.15);
    CHECK(rms_of(late, 1024u) > rms_of(early, 1024u) * 0.45);
}

int main(void)
{
    test_simultaneous_major_and_minor_chords();
    test_six_string_polyphony_and_soft_limiter();
    test_release_mute_volume_and_status_override();
    test_plucked_string_timbre_and_decay();
    test_defensive_edges();
    if (failures > 0) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("test_mix: ok\n");
    return 0;
}
