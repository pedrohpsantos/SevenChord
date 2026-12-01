#include <stdint.h>
#include <stdio.h>

#include "sc_arp.h"
#include "sevenchord_core.h"
#include "test_util.h"

static void test_empty_is_silent(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 40);
    CHECK(sc_arp_tick(&a, 100) == 0.0f);
    CHECK(sc_arp_current_note(&a) == SC_ARP_NO_NOTE);
    CHECK(sc_arp_count(&a) == 0);
}

static void test_single_note_sounds_continuously(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 40);
    sc_arp_note_on(&a, 69);
    for (int i = 0; i < 100; i++) {
        CHECK_NEAR(sc_arp_tick(&a, 7), 440.0, 0.001);
    }
    sc_arp_note_off(&a, 69);
    CHECK(sc_arp_tick(&a, 7) == 0.0f);
}

static void test_chord_cycles_in_press_order(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 40);
    uint8_t chord[SC_CHORD_STRING_COUNT];
    CHECK(sc_chord_strings(SC_CHORD_C, chord) == SC_OK);
    for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
        sc_arp_note_on(&a, chord[i]);
    }
    CHECK(sc_arp_count(&a) == 6);
    /* The first note sounds at once; one step later the next follows. */
    for (int round = 0; round < 3; round++) {
        for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
            const float f = sc_arp_tick(&a, (round == 0 && i == 0) ? 0 : 40);
            CHECK_NEAR(f, sc_midi_note_freq_hz(chord[i]), 0.001);
            CHECK(sc_arp_current_note(&a) == chord[i]);
        }
    }
}

static void test_step_boundaries(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 40);
    sc_arp_note_on(&a, 60);
    sc_arp_note_on(&a, 64);
    CHECK(sc_arp_tick(&a, 39) == sc_midi_note_freq_hz(60));
    CHECK(sc_arp_tick(&a, 1) == sc_midi_note_freq_hz(64));
    CHECK(sc_arp_tick(&a, 39) == sc_midi_note_freq_hz(64));
    CHECK(sc_arp_tick(&a, 1) == sc_midi_note_freq_hz(60));
    /* A long gap skips whole steps without losing the phase. */
    CHECK(sc_arp_tick(&a, 40 * 5 + 10) == sc_midi_note_freq_hz(64));
    CHECK(sc_arp_tick(&a, 30) == sc_midi_note_freq_hz(60));
}

static void test_release_while_playing(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 10);
    sc_arp_note_on(&a, 60);
    sc_arp_note_on(&a, 64);
    sc_arp_note_on(&a, 67);
    sc_arp_tick(&a, 10); /* now on 64 */
    CHECK(sc_arp_current_note(&a) == 64);
    sc_arp_note_off(&a, 60); /* released before the current one: current is unchanged */
    CHECK(sc_arp_current_note(&a) == 64);
    sc_arp_note_off(&a, 64); /* releasing the current note moves to the next */
    CHECK(sc_arp_current_note(&a) == 67);
    sc_arp_note_off(&a, 67);
    CHECK(sc_arp_count(&a) == 0 && sc_arp_tick(&a, 5) == 0.0f);
    /* Releasing the last item of the cycle wraps to the first. */
    sc_arp_note_on(&a, 50);
    sc_arp_note_on(&a, 51);
    sc_arp_tick(&a, 10);
    CHECK(sc_arp_current_note(&a) == 51);
    sc_arp_note_off(&a, 51);
    CHECK(sc_arp_current_note(&a) == 50);
}

static void test_duplicates_unknown_and_invalid(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 40);
    sc_arp_note_on(&a, 60);
    sc_arp_note_on(&a, 60);
    CHECK(sc_arp_count(&a) == 1);
    sc_arp_note_on(&a, 128);
    sc_arp_note_on(&a, 255);
    CHECK(sc_arp_count(&a) == 1);
    sc_arp_note_off(&a, 99); /* never held */
    CHECK(sc_arp_count(&a) == 1);
    sc_arp_note_on(&a, 127);
    sc_arp_note_on(&a, 0);
    CHECK(sc_arp_count(&a) == 3);
}

static void test_capacity_drops_oldest(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 40);
    for (uint8_t n = 0; n < SC_ARP_MAX_NOTES + 3; n++) {
        sc_arp_note_on(&a, (uint8_t)(60 + n));
    }
    CHECK(sc_arp_count(&a) == SC_ARP_MAX_NOTES);
    CHECK(sc_arp_current_note(&a) == 63); /* notes 60..62 were pushed out */
    /* The oldest remaining note is still the first of the cycle. */
    sc_arp_note_off(&a, 60); /* not held any more: ignored */
    CHECK(sc_arp_count(&a) == SC_ARP_MAX_NOTES);
}

static void test_capacity_drop_keeps_the_cycle_position(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 10);
    for (uint8_t n = 0; n < SC_ARP_MAX_NOTES; n++) {
        sc_arp_note_on(&a, (uint8_t)(60 + n));
    }
    sc_arp_tick(&a, 10);
    sc_arp_tick(&a, 10);
    sc_arp_tick(&a, 10); /* the cycle is now on the fourth note (63) */
    CHECK(sc_arp_current_note(&a) == 63);
    sc_arp_note_on(&a, 100); /* full: the oldest (60) is dropped and the cycle must not skip a note */
    CHECK(sc_arp_count(&a) == SC_ARP_MAX_NOTES);
    CHECK(sc_arp_current_note(&a) == 63);
}

static void test_clear_and_defaults(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 0);
    CHECK(a.step_ms == SC_ARP_DEFAULT_STEP_MS);
    sc_arp_note_on(&a, 60);
    sc_arp_note_on(&a, 64);
    sc_arp_tick(&a, 40);
    sc_arp_clear(&a);
    CHECK(sc_arp_count(&a) == 0 && sc_arp_tick(&a, 100) == 0.0f);
    /* After a clear, the next first note sounds immediately. */
    sc_arp_note_on(&a, 72);
    CHECK(sc_arp_current_note(&a) == 72);
}

static void test_null_arguments(void)
{
    sc_arp_init(NULL, 40);
    sc_arp_note_on(NULL, 60);
    sc_arp_note_off(NULL, 60);
    sc_arp_clear(NULL);
    CHECK(sc_arp_tick(NULL, 10) == 0.0f);
    CHECK(sc_arp_current_note(NULL) == SC_ARP_NO_NOTE);
    CHECK(sc_arp_count(NULL) == 0);
}

static void test_frequencies_match_midi_table(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 20);
    for (int c = 0; c < SC_CHORD_COUNT; c++) {
        uint8_t strings[SC_CHORD_STRING_COUNT];
        CHECK(sc_chord_strings((sc_chord_t)c, strings) == SC_OK);
        sc_arp_clear(&a);
        for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
            sc_arp_note_on(&a, strings[i]);
        }
        for (int i = 0; i < SC_CHORD_STRING_COUNT; i++) {
            const float f = sc_arp_tick(&a, i == 0 ? 0 : 20);
            CHECK(f > 20.0f && f < 20000.0f);
            CHECK_NEAR(f, sc_midi_note_freq_hz(strings[i]), 0.001);
        }
    }
}

static void test_octave_shift(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 40);
    sc_arp_note_on(&a, 60);
    CHECK_NEAR(sc_arp_tick(&a, 0), sc_midi_note_freq_hz(60), 0.001); /* default: no shift */

    CHECK(sc_arp_set_octave_shift(&a, 1));
    CHECK_NEAR(sc_arp_tick(&a, 0), 2.0 * sc_midi_note_freq_hz(60), 0.001);
    CHECK_NEAR(sc_arp_tick(&a, 0), 523.2511, 0.01); /* C5 */
    CHECK(sc_arp_current_note(&a) == 60);           /* the MIDI note itself does not change */

    CHECK(sc_arp_set_octave_shift(&a, -2));
    CHECK_NEAR(sc_arp_tick(&a, 0), 0.25 * sc_midi_note_freq_hz(60), 0.001);

    /* Out-of-range shifts are refused and the previous value is kept. */
    CHECK(!sc_arp_set_octave_shift(&a, 3));
    CHECK(!sc_arp_set_octave_shift(&a, -3));
    CHECK_NEAR(sc_arp_tick(&a, 0), 0.25 * sc_midi_note_freq_hz(60), 0.001);
    CHECK(!sc_arp_set_octave_shift(NULL, 1));

    /* A silent arpeggiator stays silent whatever the shift. */
    sc_arp_clear(&a);
    CHECK(sc_arp_set_octave_shift(&a, 2));
    CHECK(sc_arp_tick(&a, 100) == 0.0f);
}

static void test_gate_and_just_intonation(void)
{
    sc_arp_t a;
    sc_arp_init(&a, 55);
    CHECK(!sc_arp_set_gate_ms(NULL, 6));
    CHECK(!sc_arp_set_gate_ms(&a, 55));
    CHECK(!sc_arp_set_gate_ms(&a, 80));
    CHECK(sc_arp_set_gate_ms(&a, 6));
    sc_arp_set_just_intonation(NULL, true);
    sc_arp_set_just_intonation(&a, true);

    /* Single note stays continuous (no articulation gap) and uses exact 12-TET. */
    sc_arp_note_on(&a, 69);
    CHECK_NEAR(sc_arp_tick(&a, 52), 440.0, 0.001);
    CHECK_NEAR(sc_arp_tick(&a, 2), 440.0, 0.001);

    /* Major chord: pure 5:4 major third, 3:2 fifth, and upper octave ratios + 6 ms articulation gap. */
    sc_arp_clear(&a);
    sc_arp_note_on(&a, 64); /* E4 pushed before C4 to verify min-note search */
    sc_arp_note_on(&a, 60); /* C4 */
    sc_arp_note_on(&a, 67); /* G4 */
    sc_arp_note_on(&a, 72); /* C5 */
    const double c4 = sc_midi_note_freq_hz(60);
    CHECK_NEAR(sc_arp_tick(&a, 0), c4 * 1.25, 0.01); /* pure 5:4 major 3rd */
    CHECK(sc_arp_tick(&a, 49) == 0.0f);              /* inside final 6 ms gate */
    CHECK_NEAR(sc_arp_tick(&a, 6), c4, 0.01);        /* step 1: root */
    CHECK_NEAR(sc_arp_tick(&a, 55), c4 * 1.5, 0.01); /* step 2: pure 3:2 fifth */
    CHECK_NEAR(sc_arp_tick(&a, 55), c4 * 2.0, 0.01); /* step 3: pure octave */

    /* Minor third (6:5), fourth (4:3), minor/major sixth (8:5, 5:3), and fallback semitone (2). */
    sc_arp_clear(&a);
    CHECK(sc_arp_set_gate_ms(&a, 0));
    const uint8_t probes[] = {60, 63, 65, 68, 69, 62};
    const double ratios[] = {1.0, 1.2, 4.0 / 3.0, 1.6, 5.0 / 3.0, 0.0};
    for (size_t i = 0; i < sizeof(probes); i++) {
        sc_arp_note_on(&a, probes[i]);
    }
    for (size_t i = 0; i < sizeof(probes); i++) {
        const float f = sc_arp_tick(&a, i == 0 ? 0 : 55);
        const double expect = (ratios[i] > 0.0) ? (c4 * ratios[i]) : (double)sc_midi_note_freq_hz(probes[i]);
        CHECK_NEAR(f, expect, 0.02);
    }
}

int main(void)
{
    test_empty_is_silent();
    test_octave_shift();
    test_single_note_sounds_continuously();
    test_chord_cycles_in_press_order();
    test_step_boundaries();
    test_release_while_playing();
    test_duplicates_unknown_and_invalid();
    test_capacity_drops_oldest();
    test_capacity_drop_keeps_the_cycle_position();
    test_clear_and_defaults();
    test_null_arguments();
    test_frequencies_match_midi_table();
    test_gate_and_just_intonation();

    TEST_FINISH();
}
