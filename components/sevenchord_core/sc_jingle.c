#include "sc_jingle.h"

#include <stddef.h>

typedef struct {
    uint8_t key;
    uint8_t beats;
} step_t;

/* Instrumental refrain of Jingle Bells and one complete stanza of Silent Night.
 * Degrees above the seventh are in the upper octave. */
static const step_t k_bells[] = {
    {SC_CHORD_E, 1}, {SC_CHORD_E, 1}, {SC_CHORD_E, 2}, {SC_CHORD_E, 1}, {SC_CHORD_E, 1}, {SC_CHORD_E, 2},
    {SC_CHORD_E, 1}, {SC_CHORD_G, 1}, {SC_CHORD_C, 1}, {SC_CHORD_D, 1}, {SC_CHORD_E, 4}, {SC_CHORD_F, 1},
    {SC_CHORD_F, 1}, {SC_CHORD_F, 1}, {SC_CHORD_F, 1}, {SC_CHORD_F, 1}, {SC_CHORD_E, 1}, {SC_CHORD_E, 1},
    {SC_CHORD_E, 1}, {SC_CHORD_E, 1}, {SC_CHORD_D, 1}, {SC_CHORD_D, 1}, {SC_CHORD_E, 1}, {SC_CHORD_D, 2},
    {SC_CHORD_G, 2}, {SC_CHORD_E, 1}, {SC_CHORD_E, 1}, {SC_CHORD_E, 2}, {SC_CHORD_E, 1}, {SC_CHORD_E, 1},
    {SC_CHORD_E, 2}, {SC_CHORD_E, 1}, {SC_CHORD_G, 1}, {SC_CHORD_C, 1}, {SC_CHORD_D, 1}, {SC_CHORD_E, 4},
    {SC_CHORD_F, 1}, {SC_CHORD_F, 1}, {SC_CHORD_F, 1}, {SC_CHORD_F, 1}, {SC_CHORD_F, 1}, {SC_CHORD_E, 1},
    {SC_CHORD_E, 1}, {SC_CHORD_E, 1}, {SC_CHORD_G, 1}, {SC_CHORD_G, 1}, {SC_CHORD_F, 1}, {SC_CHORD_D, 1},
    {SC_CHORD_C, 4},
};

static const step_t k_silent_night[] = {
    {SC_CHORD_G, 3},
    {SC_CHORD_A, 1},
    {SC_CHORD_G, 2},
    {SC_CHORD_E, 6},
    {SC_CHORD_G, 3},
    {SC_CHORD_A, 1},
    {SC_CHORD_G, 2},
    {SC_CHORD_E, 6},
    {SC_CHORD_COUNT + SC_CHORD_D, 4},
    {SC_CHORD_COUNT + SC_CHORD_D, 2},
    {SC_CHORD_B, 6},
    {SC_CHORD_COUNT + SC_CHORD_C, 4},
    {SC_CHORD_COUNT + SC_CHORD_C, 2},
    {SC_CHORD_G, 6},
    {SC_CHORD_A, 4},
    {SC_CHORD_A, 2},
    {SC_CHORD_COUNT + SC_CHORD_C, 3},
    {SC_CHORD_B, 1},
    {SC_CHORD_A, 2},
    {SC_CHORD_G, 3},
    {SC_CHORD_A, 1},
    {SC_CHORD_G, 2},
    {SC_CHORD_E, 6},
    {SC_CHORD_A, 4},
    {SC_CHORD_A, 2},
    {SC_CHORD_COUNT + SC_CHORD_C, 3},
    {SC_CHORD_B, 1},
    {SC_CHORD_A, 2},
    {SC_CHORD_G, 3},
    {SC_CHORD_A, 1},
    {SC_CHORD_G, 2},
    {SC_CHORD_E, 6},
    {SC_CHORD_COUNT + SC_CHORD_D, 4},
    {SC_CHORD_COUNT + SC_CHORD_D, 2},
    {SC_CHORD_COUNT + SC_CHORD_F, 3},
    {SC_CHORD_COUNT + SC_CHORD_D, 1},
    {SC_CHORD_B, 2},
    {SC_CHORD_COUNT + SC_CHORD_C, 6},
    {SC_CHORD_COUNT + SC_CHORD_E, 6},
    {SC_CHORD_COUNT + SC_CHORD_C, 2},
    {SC_CHORD_G, 2},
    {SC_CHORD_E, 2},
    {SC_CHORD_G, 3},
    {SC_CHORD_F, 1},
    {SC_CHORD_D, 2},
    {SC_CHORD_C, 12},
};

static const struct {
    const step_t *steps;
    size_t count;
    unsigned unit_ms;
} k_scores[SC_JINGLE_COUNT] = {
    {k_bells, sizeof(k_bells) / sizeof(k_bells[0]), 200u},
    {k_silent_night, sizeof(k_silent_night) / sizeof(k_silent_night[0]), 175u},
};

int sc_jingle_key_at(unsigned song, uint32_t elapsed_ms, unsigned *octave)
{
    if (octave != NULL) {
        *octave = 0u;
    }
    if (song >= SC_JINGLE_COUNT) {
        return SC_JINGLE_DONE;
    }
    for (size_t i = 0; i < k_scores[song].count; ++i) {
        const step_t step = k_scores[song].steps[i];
        const unsigned duration = k_scores[song].unit_ms * step.beats;
        if (elapsed_ms < duration) {
            if (elapsed_ms >= duration - 25u) {
                return SC_JINGLE_REST;
            }
            if (octave != NULL) {
                *octave = (unsigned)(step.key / SC_CHORD_COUNT);
            }
            return (int)(step.key % SC_CHORD_COUNT);
        }
        elapsed_ms -= duration;
    }
    return SC_JINGLE_DONE;
}

int sc_jingle_at(unsigned song, uint32_t elapsed_ms)
{
    return sc_jingle_key_at(song, elapsed_ms, NULL);
}
