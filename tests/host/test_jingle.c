#include "sc_jingle.h"

#include <stdint.h>

#include "test_util.h"

int main(void)
{
    /* Musical time is absolute: a late wakeup jumps directly to the current note. */
    CHECK(sc_jingle_at(0, 0) == SC_CHORD_E);
    CHECK(sc_jingle_at(0, 195) == SC_JINGLE_REST);
    CHECK(sc_jingle_at(0, 200) == SC_CHORD_E);
    CHECK(sc_jingle_at(1, 0) == SC_CHORD_G);

    for (unsigned song = 0; song < SC_JINGLE_COUNT; ++song) {
        unsigned sounded = 0;
        unsigned rests = 0;
        unsigned time = 0;
        for (; time < 60000; time += 10) {
            const int n = sc_jingle_at(song, time);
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
        CHECK(time >= 12000 && time < 60000 && sounded > rests && rests > 0);
    }

    CHECK(sc_jingle_at(SC_JINGLE_COUNT, 0) == SC_JINGLE_DONE);
    CHECK(sc_jingle_at(0, UINT32_MAX) == SC_JINGLE_DONE);

    unsigned octave = 99;
    CHECK(sc_jingle_key_at(SC_JINGLE_COUNT, 0, &octave) == SC_JINGLE_DONE && octave == 0);
    CHECK(sc_jingle_key_at(1, 4200, &octave) == SC_CHORD_D && octave == 1);
    CHECK(sc_jingle_key_at(1, UINT32_MAX, &octave) == SC_JINGLE_DONE && octave == 0);
    CHECK(sc_jingle_at(0, 12799) == SC_JINGLE_REST && sc_jingle_at(0, 12800) == SC_JINGLE_DONE);

    TEST_FINISH();
}
