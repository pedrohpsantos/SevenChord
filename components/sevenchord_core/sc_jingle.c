#include "sc_jingle.h"

#include <stddef.h>
#include <string.h>

typedef struct {
    uint8_t key;
    uint8_t beats;
} step_t;

/* One complete stanza of Silent Night ("Noite Feliz").
 * Degrees above the seventh are in the upper octave. */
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
    const char *name;
    const step_t *steps;
    size_t count;
    unsigned unit_ms;
} k_scores[SC_JINGLE_COUNT] = {
    {"Noite Feliz", k_silent_night, sizeof(k_silent_night) / sizeof(k_silent_night[0]), 175u},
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

const char *sc_jingle_name(unsigned song)
{
    if (song >= SC_JINGLE_COUNT) {
        return NULL;
    }
    return k_scores[song].name;
}

static bool parse_bool_char(char c, bool *out)
{
    if (c == '0') {
        *out = false;
        return true;
    }
    if (c == '1') {
        *out = true;
        return true;
    }
    return false;
}

bool sc_jingle_parse_cmd(const char *line, sc_jingle_cmd_t *out)
{
    if (line == NULL || out == NULL) {
        return false;
    }
    size_t len = strlen(line);
    while (len > 0u && (line[len - 1u] == '\n' || line[len - 1u] == '\r')) {
        len--;
    }
    if (len < 4u || line[0] != '~' || line[2] != ' ') {
        return false;
    }
    if (line[1] == 'R') {
        bool rep = false;
        if (len != 4u || !parse_bool_char(line[3], &rep)) {
            return false;
        }
        out->type = SC_JINGLE_CMD_SET_REPEAT;
        out->song = 0u;
        out->repeat = rep;
        return true;
    }
    if (line[1] != 'J') {
        return false;
    }
    if (len == 7u && line[3] == '-' && line[4] == '1' && line[5] == ' ') {
        bool rep = false;
        if (!parse_bool_char(line[6], &rep)) {
            return false;
        }
        out->type = SC_JINGLE_CMD_STOP;
        out->song = 0u;
        out->repeat = rep;
        return true;
    }
    if (len == 6u && line[3] >= '0' && line[3] <= '9' && line[4] == ' ') {
        const unsigned song = (unsigned)(line[3] - '0');
        bool rep = false;
        if (song >= SC_JINGLE_COUNT || !parse_bool_char(line[5], &rep)) {
            return false;
        }
        out->type = SC_JINGLE_CMD_PLAY;
        out->song = (uint8_t)song;
        out->repeat = rep;
        return true;
    }
    return false;
}
