#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sevenchord_core.h"
#include "test_util.h"

static const uint8_t k_expected_roots[SC_CHORD_COUNT] = {60, 62, 64, 65, 67, 69, 71};
static const uint8_t k_expected_intervals[SC_CHORD_TRIAD_SIZE] = {0, 4, 7};
static const char *const k_expected_names[SC_CHORD_COUNT] = {"C", "D", "E", "F", "G", "A", "B"};

static void test_seven_chords(void)
{
    CHECK(SC_CHORD_COUNT == 7);
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        uint8_t note = 0;
        uint8_t triad[SC_CHORD_TRIAD_SIZE] = {0};
        CHECK(sc_chord_root_note((sc_chord_t)c, &note) == SC_OK);
        CHECK(sc_chord_triad((sc_chord_t)c, triad) == SC_OK);
        CHECK(sc_chord_name((sc_chord_t)c) != NULL);
    }
}

static void test_roots(void)
{
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        uint8_t note = 0;
        CHECK(sc_chord_root_note((sc_chord_t)c, &note) == SC_OK);
        CHECK(note == k_expected_roots[c]);
    }
}

static void test_triads(void)
{
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        uint8_t triad[SC_CHORD_TRIAD_SIZE] = {0};
        CHECK(sc_chord_triad((sc_chord_t)c, triad) == SC_OK);
        for (int i = 0; i < SC_CHORD_TRIAD_SIZE; i++) {
            CHECK(triad[i] == k_expected_roots[c] + k_expected_intervals[i]);
        }
    }
}

static void test_boundaries(void)
{
    uint8_t note = 0;
    CHECK(sc_chord_root_note(SC_CHORD_C, &note) == SC_OK);
    CHECK(note == 60);
    CHECK(sc_chord_root_note(SC_CHORD_B, &note) == SC_OK);
    CHECK(note == 71);
    CHECK(sc_chord_name(SC_CHORD_C) != NULL);
    CHECK(sc_chord_name(SC_CHORD_B) != NULL);
}

static void test_invalid_enums(void)
{
    const sc_chord_t invalid[] = {
        (sc_chord_t)-1,
        SC_CHORD_COUNT,
        (sc_chord_t)255,
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        uint8_t note = 64;
        uint8_t triad[SC_CHORD_TRIAD_SIZE] = {64, 68, 71};

        CHECK(sc_chord_root_note(invalid[i], &note) == SC_ERR_INVALID_ARG);
        CHECK(note == 64);

        CHECK(sc_chord_triad(invalid[i], triad) == SC_ERR_INVALID_ARG);
        CHECK(triad[0] == 64 && triad[1] == 68 && triad[2] == 71);

        CHECK(sc_chord_name(invalid[i]) == NULL);
    }
}

static void test_null_pointers(void)
{
    CHECK(sc_chord_root_note(SC_CHORD_C, NULL) == SC_ERR_INVALID_ARG);
    CHECK(sc_chord_triad(SC_CHORD_C, NULL) == SC_ERR_INVALID_ARG);
}

static void test_names(void)
{
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        const char *name = sc_chord_name((sc_chord_t)c);
        CHECK(name != NULL && strcmp(name, k_expected_names[c]) == 0);
    }
}

static void test_strings(void)
{
    static const uint8_t offsets[SC_CHORD_STRING_COUNT] = {0, 4, 7, 12, 16, 19};
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        uint8_t strings[SC_CHORD_STRING_COUNT] = {0};
        CHECK(sc_chord_strings((sc_chord_t)c, strings) == SC_OK);
        for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
            CHECK(strings[i] == k_expected_roots[c] + offsets[i]);
        }
        for (int i = 1; i < SC_CHORD_STRING_COUNT; i++) {
            CHECK(strings[i] > strings[i - 1]);
        }
    }
}

static void test_strings_invalid(void)
{
    const sc_chord_t invalid[] = {(sc_chord_t)-1, SC_CHORD_COUNT, (sc_chord_t)255};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        uint8_t strings[SC_CHORD_STRING_COUNT] = {1, 2, 3, 4, 5, 6};
        CHECK(sc_chord_strings(invalid[i], strings) == SC_ERR_INVALID_ARG);
        CHECK(strings[0] == 1 && strings[5] == 6);
    }
    CHECK(sc_chord_strings(SC_CHORD_C, NULL) == SC_ERR_INVALID_ARG);
}

static void test_note_frequency(void)
{
    CHECK_NEAR(sc_midi_note_freq_hz(69), 440.0, 0.001);
    CHECK_NEAR(sc_midi_note_freq_hz(81), 880.0, 0.01);
    CHECK_NEAR(sc_midi_note_freq_hz(57), 220.0, 0.01);
    CHECK_NEAR(sc_midi_note_freq_hz(60), 261.6256, 0.01);
    CHECK_NEAR(sc_midi_note_freq_hz(0), 8.1758, 0.001);
    CHECK_NEAR(sc_midi_note_freq_hz(127), 12543.85, 0.5);
    CHECK(sc_midi_note_freq_hz(128) == 0.0f);
    CHECK(sc_midi_note_freq_hz(255) == 0.0f);
    for (int n = 1; n <= 127; n++) {
        CHECK(sc_midi_note_freq_hz((uint8_t)n) > sc_midi_note_freq_hz((uint8_t)(n - 1)));
    }
}

static void test_chord_frequencies(void)
{
    /* Every string of every chord must map to an audible, finite frequency. */
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        uint8_t strings[SC_CHORD_STRING_COUNT];
        CHECK(sc_chord_strings((sc_chord_t)c, strings) == SC_OK);
        for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
            float f = sc_midi_note_freq_hz(strings[i]);
            CHECK(f > 20.0f && f < 20000.0f);
        }
    }
    uint8_t c_strings[SC_CHORD_STRING_COUNT];
    CHECK(sc_chord_strings(SC_CHORD_C, c_strings) == SC_OK);
    CHECK_NEAR(sc_midi_note_freq_hz(c_strings[0]), 261.6256, 0.01);
    CHECK_NEAR(sc_midi_note_freq_hz(c_strings[3]), 523.2511, 0.02);
}

static void test_strings_ex(void)
{
    uint8_t n[SC_CHORD_STRING_COUNT];
    uint8_t ref[SC_CHORD_STRING_COUNT];

    /* Major without shift is exactly the original six strings. */
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        CHECK(sc_chord_strings_ex((sc_chord_t)c, SC_QUALITY_MAJOR, 0, n) == SC_OK);
        CHECK(sc_chord_strings((sc_chord_t)c, ref) == SC_OK);
        for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
            CHECK(n[i] == ref[i]);
        }
    }

    /* C minor: root, minor third, fifth, then the same an octave up. */
    const uint8_t c_minor[SC_CHORD_STRING_COUNT] = {60, 63, 67, 72, 75, 79};
    CHECK(sc_chord_strings_ex(SC_CHORD_C, SC_QUALITY_MINOR, 0, n) == SC_OK);
    for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        CHECK(n[i] == c_minor[i]);
    }

    /* Flat lowers every string by one semitone, sharp raises it. */
    const uint8_t c_flat[SC_CHORD_STRING_COUNT] = {59, 63, 66, 71, 75, 78};
    CHECK(sc_chord_strings_ex(SC_CHORD_C, SC_QUALITY_MAJOR, -1, n) == SC_OK);
    for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        CHECK(n[i] == c_flat[i]);
    }
    const uint8_t cm_sharp[SC_CHORD_STRING_COUNT] = {61, 64, 68, 73, 76, 80};
    CHECK(sc_chord_strings_ex(SC_CHORD_C, SC_QUALITY_MINOR, 1, n) == SC_OK);
    for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        CHECK(n[i] == cm_sharp[i]);
    }

    /* Every combination stays a valid MIDI note. */
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        for (int q = 0; q < SC_QUALITY_COUNT; q++) {
            for (int sh = -SC_SHIFT_MAX; sh <= SC_SHIFT_MAX; sh++) {
                CHECK(sc_chord_strings_ex((sc_chord_t)c, (sc_quality_t)q, sh, n) == SC_OK);
                for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
                    CHECK(n[i] <= 127);
                }
            }
        }
    }
}

static void test_strings_ex_invalid(void)
{
    uint8_t n[SC_CHORD_STRING_COUNT];
    for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        n[i] = 0xEE;
    }
    CHECK(sc_chord_strings_ex(SC_CHORD_COUNT, SC_QUALITY_MAJOR, 0, n) == SC_ERR_INVALID_ARG);
    CHECK(sc_chord_strings_ex((sc_chord_t)-1, SC_QUALITY_MAJOR, 0, n) == SC_ERR_INVALID_ARG);
    CHECK(sc_chord_strings_ex(SC_CHORD_C, SC_QUALITY_COUNT, 0, n) == SC_ERR_INVALID_ARG);
    CHECK(sc_chord_strings_ex(SC_CHORD_C, (sc_quality_t)-1, 0, n) == SC_ERR_INVALID_ARG);
    CHECK(sc_chord_strings_ex(SC_CHORD_C, SC_QUALITY_MAJOR, SC_SHIFT_MAX + 1, n) == SC_ERR_INVALID_ARG);
    CHECK(sc_chord_strings_ex(SC_CHORD_C, SC_QUALITY_MAJOR, -SC_SHIFT_MAX - 1, n) == SC_ERR_INVALID_ARG);
    CHECK(sc_chord_strings_ex(SC_CHORD_C, SC_QUALITY_MAJOR, 0, NULL) == SC_ERR_INVALID_ARG);
    for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        CHECK(n[i] == 0xEE); /* left untouched on error */
    }
}

static void test_buzzer_duty_curve(void)
{
    /* Invalid or silent inputs return 0. */
    CHECK(sc_buzzer_duty_for_hz(0.0f, 100, 8, 1023) == 0);
    CHECK(sc_buzzer_duty_for_hz(-10.0f, 100, 8, 1023) == 0);
    CHECK(sc_buzzer_duty_for_hz(523.25f, 0, 8, 1023) == 0);
    CHECK(sc_buzzer_duty_for_hz(523.25f, 100, 0, 1023) == 0);
    CHECK(sc_buzzer_duty_for_hz(523.25f, 100, 8, 0) == 0);

    /* Low notes get a fuller fundamental duty; high notes taper off near the ~2.2 kHz resonance. */
    const uint16_t d_low = sc_buzzer_duty_for_hz(523.25f, 100, 8, 1023);
    const uint16_t d_mid = sc_buzzer_duty_for_hz(1100.0f, 100, 8, 1023);
    const uint16_t d_high = sc_buzzer_duty_for_hz(1975.53f, 100, 8, 1023);
    const uint16_t d_very_low = sc_buzzer_duty_for_hz(200.0f, 100, 8, 1023);
    const uint16_t d_very_high = sc_buzzer_duty_for_hz(4000.0f, 100, 8, 1023);
    CHECK(d_very_low >= d_low && d_low > d_mid && d_mid > d_high && d_high >= d_very_high);
    CHECK(d_very_high > 0);

    /* Volume scaling: louder volume increases duty; very quiet non-zero volume clamps to at least 1. */
    CHECK(sc_buzzer_duty_for_hz(1100.0f, 50, 8, 1023) < d_mid);
    CHECK(sc_buzzer_duty_for_hz(1100.0f, 112, 8, 1023) > d_mid);
    CHECK(sc_buzzer_duty_for_hz(1100.0f, 200, 8, 1023) == sc_buzzer_duty_for_hz(1100.0f, 127, 8, 1023));
    CHECK(sc_buzzer_duty_for_hz(4000.0f, 1, 1, 10) == 1);

    /* Duty never exceeds 33 % (cancels 3rd/6th/9th harmonics). */
    const uint16_t d_cap = sc_buzzer_duty_for_hz(200.0f, 127, 30, 1023);
    CHECK(d_cap <= (uint16_t)((33u * 1023u) / 100u + 1u));
}

int main(void)
{
    test_seven_chords();
    test_roots();
    test_triads();
    test_boundaries();
    test_invalid_enums();
    test_null_pointers();
    test_names();
    test_strings();
    test_strings_invalid();
    test_strings_ex();
    test_strings_ex_invalid();
    test_note_frequency();
    test_chord_frequencies();
    test_buzzer_duty_curve();

    TEST_FINISH();
}
