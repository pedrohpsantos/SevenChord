#include "sc_jingle.h"

#include <stdint.h>
#include <string.h>

#include "test_util.h"

static void test_score_and_name(void)
{
    /* Musical time is absolute: a late wakeup jumps directly to the current note. */
    CHECK(SC_JINGLE_COUNT == 1u);
    CHECK(strcmp(sc_jingle_name(0), "Noite Feliz") == 0);
    CHECK(sc_jingle_name(SC_JINGLE_COUNT) == NULL);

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
    CHECK(sc_jingle_key_at(0, 4200, &octave) == SC_CHORD_D && octave == 1);
    CHECK(sc_jingle_key_at(0, UINT32_MAX, &octave) == SC_JINGLE_DONE && octave == 0);
}

static void test_cmd_parser(void)
{
    sc_jingle_cmd_t cmd = {.type = SC_JINGLE_CMD_STOP, .song = 9, .repeat = false};

    CHECK(sc_jingle_parse_cmd("~J 0 1\r\n", &cmd));
    CHECK(cmd.type == SC_JINGLE_CMD_PLAY && cmd.song == 0 && cmd.repeat);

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
        "~R 2",    "~R 10",   "~J 1 0", /* out of range for SC_JINGLE_COUNT == 1 */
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
    test_score_and_name();
    test_cmd_parser();
    TEST_FINISH();
}
