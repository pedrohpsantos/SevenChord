#include "sc_jingle.h"

#include <stdint.h>
#include <string.h>

#include "test_util.h"

static size_t active_strings(const sc_jingle_frame_t *f)
{
    size_t n = 0;
    for (size_t i = 0; i < SC_CHORD_STRING_COUNT; ++i) {
        if (f->string_active[i]) {
            ++n;
        }
    }
    return n;
}

static void test_metadata_and_mode_mapping(void)
{
    CHECK(SC_JINGLE_COUNT == 3u);
    CHECK(strcmp(sc_jingle_name(SC_JINGLE_SONG_SILENT_NIGHT), "Noite Feliz") == 0);
    CHECK(strcmp(sc_jingle_name(SC_JINGLE_SONG_MERRY_CHORDS), "Desejamos um Feliz Natal") == 0);
    CHECK(strcmp(sc_jingle_name(SC_JINGLE_SONG_JINGLE_STRUM), "Bate o Sino") == 0);
    CHECK(sc_jingle_name(SC_JINGLE_COUNT) == NULL);

    CHECK(sc_jingle_style(SC_JINGLE_SONG_SILENT_NIGHT) == SC_JINGLE_STYLE_NOTE);
    CHECK(sc_jingle_style(SC_JINGLE_SONG_MERRY_CHORDS) == SC_JINGLE_STYLE_CHORD);
    CHECK(sc_jingle_style(SC_JINGLE_SONG_JINGLE_STRUM) == SC_JINGLE_STYLE_STRUM);
    CHECK(sc_jingle_style(SC_JINGLE_COUNT) == SC_JINGLE_STYLE_NOTE);

    CHECK(sc_jingle_song_for_mode(SC_MODE_NOTE) == SC_JINGLE_SONG_SILENT_NIGHT);
    CHECK(sc_jingle_song_for_mode(SC_MODE_BUTTON) == SC_JINGLE_SONG_MERRY_CHORDS);
    CHECK(sc_jingle_song_for_mode(SC_MODE_STRUM) == SC_JINGLE_SONG_JINGLE_STRUM);
}

static void test_note_jingle_silent_night(void)
{
    /* Musical time is absolute: a late wakeup jumps directly to the current note. */
    CHECK(sc_jingle_at(0, 0) == SC_CHORD_G);
    CHECK(sc_jingle_at(0, 505) == SC_JINGLE_REST);
    CHECK(sc_jingle_at(0, 525) == SC_CHORD_A);

    unsigned sounded = 0;
    unsigned rests = 0;
    unsigned time = 0;
    for (; time < 60000; time += 10) {
        const int n = sc_jingle_at(0, time);
        if (n == SC_JINGLE_DONE) {
            break;
        }
        CHECK(n >= SC_JINGLE_REST && n < SC_CHORD_COUNT);
        if (n == SC_JINGLE_REST) {
            ++rests;
        } else {
            ++sounded;
        }
    }
    CHECK(time >= 20000 && time < 60000 && sounded > rests && rests > 0);

    CHECK(sc_jingle_at(SC_JINGLE_COUNT, 0) == SC_JINGLE_DONE);
    CHECK(sc_jingle_at(0, UINT32_MAX) == SC_JINGLE_DONE);

    unsigned octave = 99;
    CHECK(sc_jingle_key_at(SC_JINGLE_COUNT, 0, &octave) == SC_JINGLE_DONE && octave == 0);
    CHECK(sc_jingle_key_at(0, 0, &octave) == SC_CHORD_G && octave == 0);
    CHECK(sc_jingle_key_at(0, 4200, &octave) == SC_CHORD_D && octave == 1);
    CHECK(sc_jingle_key_at(0, UINT32_MAX, &octave) == SC_JINGLE_DONE && octave == 0);
}

static void test_chord_jingle_merry_christmas(void)
{
    sc_jingle_frame_t f;
    /* First chord is C major: strictly 3 simultaneous triad notes (60, 64, 67), never 6. */
    CHECK(sc_jingle_eval(SC_JINGLE_SONG_MERRY_CHORDS, 0, &f));
    CHECK(!f.done && f.style == SC_JINGLE_STYLE_CHORD && f.chord == SC_CHORD_C && f.quality == SC_QUALITY_MAJOR);
    CHECK(active_strings(&f) == SC_CHORD_TRIAD_SIZE);
    CHECK(f.notes[0] == 60 && f.notes[1] == 64 && f.notes[2] == 67);
    CHECK(!f.string_active[3] && !f.string_active[4] && !f.string_active[5]);

    /* Articulation rest at the end of the first chord (2 * 240 - 35 = 445 ms). */
    CHECK(sc_jingle_eval(SC_JINGLE_SONG_MERRY_CHORDS, 450, &f));
    CHECK(active_strings(&f) == 0);

    /* Walk the entire score: every sounded frame has exactly 3 notes and includes both major and minor chords. */
    bool saw_major = false;
    bool saw_minor = false;
    unsigned rests = 0;
    unsigned time = 0;
    for (; time < 30000; time += 10) {
        if (!sc_jingle_eval(SC_JINGLE_SONG_MERRY_CHORDS, time, &f)) {
            CHECK(f.done && active_strings(&f) == 0);
            break;
        }
        const size_t n = active_strings(&f);
        CHECK(n == 0 || n == SC_CHORD_TRIAD_SIZE);
        if (n == 0) {
            ++rests;
        } else {
            saw_major = saw_major || (f.quality == SC_QUALITY_MAJOR);
            saw_minor = saw_minor || (f.quality == SC_QUALITY_MINOR);
            for (size_t s = 0; s < SC_CHORD_TRIAD_SIZE; ++s) {
                CHECK(f.notes[s] >= 48 && f.notes[s] <= 96 && f.velocities[s] >= 1 && f.velocities[s] <= 127);
            }
        }
    }
    CHECK(time >= 8000 && time < 30000 && saw_major && saw_minor && rests > 0);
    unsigned oct = 5;
    CHECK(sc_jingle_key_at(SC_JINGLE_SONG_MERRY_CHORDS, 0, &oct) == SC_CHORD_C && oct == 0);
}

static void test_strum_jingle_bate_o_sino(void)
{
    sc_jingle_frame_t f;
    /* Down-strum at t=0: string 0 starts first, then cascades 0->5. */
    CHECK(sc_jingle_eval(SC_JINGLE_SONG_JINGLE_STRUM, 0, &f));
    CHECK(!f.done && f.style == SC_JINGLE_STYLE_STRUM && f.chord == SC_CHORD_C);
    CHECK(active_strings(&f) == 1 && f.string_active[0] && !f.string_active[5]);
    CHECK(sc_jingle_eval(SC_JINGLE_SONG_JINGLE_STRUM, 120, &f));
    CHECK(active_strings(&f) == SC_CHORD_STRING_COUNT);

    /* Up-strum on beat 5 (800 ms into bar 1): string 5 starts first, cascading 5->0. */
    CHECK(sc_jingle_eval(SC_JINGLE_SONG_JINGLE_STRUM, 800, &f));
    CHECK(active_strings(&f) == 1 && f.string_active[5] && !f.string_active[0]);
    CHECK(sc_jingle_eval(SC_JINGLE_SONG_JINGLE_STRUM, 920, &f));
    CHECK(active_strings(&f) == SC_CHORD_STRING_COUNT);

    /* Walk the whole score to completion: verify progression, full 6-string sweeps, and rests. */
    bool saw_full_six = false;
    bool saw_rest = false;
    unsigned time = 0;
    for (; time < 30000; time += 10) {
        if (!sc_jingle_eval(SC_JINGLE_SONG_JINGLE_STRUM, time, &f)) {
            CHECK(f.done && active_strings(&f) == 0);
            break;
        }
        const size_t n = active_strings(&f);
        if (n == SC_CHORD_STRING_COUNT) {
            saw_full_six = true;
        } else if (n == 0) {
            saw_rest = true;
        }
        for (size_t s = 0; s < SC_CHORD_STRING_COUNT; ++s) {
            if (f.string_active[s]) {
                CHECK(f.notes[s] <= 127 && f.velocities[s] >= 1 && f.velocities[s] <= 127);
            }
        }
    }
    CHECK(time >= 10000 && time < 30000 && saw_full_six && saw_rest);

    /* Invalid calls. */
    CHECK(!sc_jingle_eval(0, 0, NULL));
    CHECK(!sc_jingle_eval(SC_JINGLE_COUNT, 0, &f) && f.done);
}

static void test_cmd_parser(void)
{
    sc_jingle_cmd_t cmd = {.type = SC_JINGLE_CMD_STOP, .song = 9, .repeat = false};

    for (unsigned s = 0; s < SC_JINGLE_COUNT; ++s) {
        char line[12];
        line[0] = '~';
        line[1] = 'J';
        line[2] = ' ';
        line[3] = (char)('0' + s);
        line[4] = ' ';
        line[5] = '1';
        line[6] = '\r';
        line[7] = '\n';
        line[8] = '\0';
        CHECK(sc_jingle_parse_cmd(line, &cmd));
        CHECK(cmd.type == SC_JINGLE_CMD_PLAY && cmd.song == s && cmd.repeat);
    }

    CHECK(sc_jingle_parse_cmd("~J 0 0\n", &cmd));
    CHECK(cmd.type == SC_JINGLE_CMD_PLAY && cmd.song == 0 && !cmd.repeat);

    CHECK(sc_jingle_parse_cmd("~J -1 0", &cmd));
    CHECK(cmd.type == SC_JINGLE_CMD_STOP && cmd.song == 0 && !cmd.repeat);

    CHECK(sc_jingle_parse_cmd("~J -1 1", &cmd));
    CHECK(cmd.type == SC_JINGLE_CMD_STOP && cmd.repeat);

    CHECK(sc_jingle_parse_cmd("~R 1\n", &cmd));
    CHECK(cmd.type == SC_JINGLE_CMD_SET_REPEAT && cmd.repeat);

    CHECK(sc_jingle_parse_cmd("~R 0", &cmd));
    CHECK(cmd.type == SC_JINGLE_CMD_SET_REPEAT && !cmd.repeat);

    /* Invalid lines must be rejected without modifying the output struct. */
    const sc_jingle_cmd_t sentinel = {.type = SC_JINGLE_CMD_PLAY, .song = 7, .repeat = true};
    const char *const invalid[] = {
        "",        "~J",      "X J 0 1", "~JX0 1", "~X 0 1",
        "~R 2",    "~R 10",   "~J 3 0", /* out of range for SC_JINGLE_COUNT == 3 */
        "~J 0 2",                       /* invalid repeat */
        "~J -1 2",                      /* invalid repeat on stop */
        "~J -2 0", "~J -1x0", "~J a 0",  "~J 0x0", "~J 0 1 extra",
    };
    CHECK(!sc_jingle_parse_cmd(NULL, &cmd));
    CHECK(!sc_jingle_parse_cmd("~J 0 1", NULL));
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        cmd = sentinel;
        CHECK(!sc_jingle_parse_cmd(invalid[i], &cmd));
        CHECK(cmd.type == sentinel.type && cmd.song == sentinel.song && cmd.repeat == sentinel.repeat);
    }
}

int main(void)
{
    test_metadata_and_mode_mapping();
    test_note_jingle_silent_night();
    test_chord_jingle_merry_christmas();
    test_strum_jingle_bate_o_sino();
    test_cmd_parser();
    TEST_FINISH();
}
