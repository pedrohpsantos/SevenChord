#include "sc_jingle.h"
#include <stddef.h>

typedef struct {
    uint8_t key, beats;
} step_t;

/* Opening phrases of Jingle Bells and Silent Night, in C major. */
static const step_t bells[] = {{SC_CHORD_E, 1}, {SC_CHORD_E, 1}, {SC_CHORD_E, 2}, {SC_CHORD_E, 1},
                               {SC_CHORD_E, 1}, {SC_CHORD_E, 2}, {SC_CHORD_E, 1}, {SC_CHORD_G, 1},
                               {SC_CHORD_C, 1}, {SC_CHORD_D, 1}, {SC_CHORD_E, 4}};
static const step_t silent_night[] = {{SC_CHORD_G, 3}, {SC_CHORD_A, 1}, {SC_CHORD_G, 2}, {SC_CHORD_E, 6},
                                      {SC_CHORD_G, 3}, {SC_CHORD_A, 1}, {SC_CHORD_G, 2}, {SC_CHORD_E, 6}};
static const struct {
    const step_t *steps;
    size_t count;
    unsigned unit_ms;
} scores[SC_JINGLE_COUNT] = {{bells, sizeof(bells) / sizeof(bells[0]), 200},
                             {silent_night, sizeof(silent_night) / sizeof(silent_night[0]), 175}};

int sc_jingle_at(unsigned song, uint32_t elapsed_ms)
{
    if (song >= SC_JINGLE_COUNT)
        return SC_JINGLE_DONE;
    for (size_t i = 0; i < scores[song].count; ++i) {
        step_t step = scores[song].steps[i];
        unsigned duration = scores[song].unit_ms * step.beats;
        if (elapsed_ms < duration)
            return elapsed_ms < duration - 25u ? step.key : SC_JINGLE_REST;
        elapsed_ms -= duration;
    }
    return SC_JINGLE_DONE;
}
