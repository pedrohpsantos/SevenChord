#include "sc_jingle.h"

#include <stddef.h>
#include <string.h>

typedef struct {
    uint8_t key;
    uint8_t beats;
} note_step_t;

typedef struct {
    uint8_t chord;
    uint8_t quality;
    uint8_t beats;
    uint8_t velocity;
} chord_step_t;

typedef struct {
    uint8_t chord;
    uint8_t quality;
    uint8_t up; /* 0 = down strum (0->5), 1 = up strum (5->0) */
    uint8_t beats;
    uint8_t velocity;
} strum_step_t;

#define NOTE_REST_MS 25u
#define CHORD_REST_MS 35u
#define STRUM_REST_MS 30u
#define STRUM_CASCADE_MS 22u
#define NOTE_DEFAULT_VEL 100u

/* Song 0 (Modo Nota): One complete stanza of Silent Night ("Noite Feliz").
 * Degrees >= SC_CHORD_COUNT are in the upper octave. */
static const note_step_t k_silent_night[] = {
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

/* Song 1 (Modo Acorde): "Desejamos um Feliz Natal" (We Wish You a Merry Christmas), 3/4 waltz
 * in simultaneous 3-note triads (major and minor chords). Unit = 240 ms. */
static const chord_step_t k_merry_chords[] = {
    /* Estrofe: C -> F -> D -> G -> Em -> Am -> F -> G -> C */
    {SC_CHORD_C, SC_QUALITY_MAJOR, 2, 108},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 84},
    {SC_CHORD_F, SC_QUALITY_MAJOR, 2, 108},
    {SC_CHORD_F, SC_QUALITY_MAJOR, 1, 84},
    {SC_CHORD_D, SC_QUALITY_MAJOR, 2, 108},
    {SC_CHORD_D, SC_QUALITY_MAJOR, 1, 84},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 2, 108},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 1, 84},
    {SC_CHORD_E, SC_QUALITY_MINOR, 2, 104},
    {SC_CHORD_E, SC_QUALITY_MINOR, 1, 84},
    {SC_CHORD_A, SC_QUALITY_MINOR, 2, 104},
    {SC_CHORD_F, SC_QUALITY_MAJOR, 1, 92},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 3, 108},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 3, 112},
    /* Refrao: C -> G -> Am -> G -> C -> F -> D -> G -> C */
    {SC_CHORD_C, SC_QUALITY_MAJOR, 2, 106},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 84},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 2, 106},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 1, 84},
    {SC_CHORD_A, SC_QUALITY_MINOR, 2, 104},
    {SC_CHORD_A, SC_QUALITY_MINOR, 1, 84},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 2, 108},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 1, 84},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 2, 108},
    {SC_CHORD_F, SC_QUALITY_MAJOR, 1, 96},
    {SC_CHORD_D, SC_QUALITY_MAJOR, 1, 96},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 2, 108},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 6, 114},
};

/* Song 2 (Modo Palhetada / Violao): "Bate o Sino" (Jingle Bells chorus) in 4/4 acoustic guitar
 * strumming alternating down (0->5) and up (5->0) strokes across all 6 strings. Unit = 200 ms. */
static const strum_step_t k_jingle_strum[] = {
    /* Bar 1: C */
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 110},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 98},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 1, 84},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 1, 96},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 2, 86},
    /* Bar 2: C */
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 110},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 98},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 1, 84},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 1, 96},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 2, 86},
    /* Bar 3: F -> C */
    {SC_CHORD_F, SC_QUALITY_MAJOR, 0, 2, 112},
    {SC_CHORD_F, SC_QUALITY_MAJOR, 0, 2, 96},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 106},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 2, 86},
    /* Bar 4: D -> G */
    {SC_CHORD_D, SC_QUALITY_MAJOR, 0, 2, 108},
    {SC_CHORD_D, SC_QUALITY_MAJOR, 1, 2, 86},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 0, 2, 112},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 1, 2, 88},
    /* Bar 5: C */
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 110},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 98},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 1, 84},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 1, 96},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 2, 86},
    /* Bar 6: C */
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 110},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 98},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 1, 84},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 1, 96},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 2, 86},
    /* Bar 7: F -> C */
    {SC_CHORD_F, SC_QUALITY_MAJOR, 0, 2, 112},
    {SC_CHORD_F, SC_QUALITY_MAJOR, 0, 2, 96},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 106},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 2, 86},
    /* Bar 8: G -> C (sustained finish) */
    {SC_CHORD_G, SC_QUALITY_MAJOR, 0, 2, 112},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 0, 2, 100},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 6, 116},
};

static const struct {
    const char *name;
    sc_jingle_style_t style;
    unsigned unit_ms;
} k_songs[SC_JINGLE_COUNT] = {
    {"Noite Feliz", SC_JINGLE_STYLE_NOTE, 175u},
    {"Desejamos um Feliz Natal", SC_JINGLE_STYLE_CHORD, 240u},
    {"Bate o Sino", SC_JINGLE_STYLE_STRUM, 200u},
};

static void reset_frame(sc_jingle_frame_t *out, sc_jingle_style_t style, bool done)
{
    memset(out, 0, sizeof(*out));
    out->done = done;
    out->style = style;
    out->chord = -1;
    out->quality = SC_QUALITY_MAJOR;
    out->shift = 0;
}

static bool eval_note_song(uint32_t elapsed_ms, sc_jingle_frame_t *out)
{
    const size_t count = sizeof(k_silent_night) / sizeof(k_silent_night[0]);
    const unsigned unit_ms = k_songs[SC_JINGLE_SONG_SILENT_NIGHT].unit_ms;
    for (size_t i = 0; i < count; ++i) {
        const note_step_t step = k_silent_night[i];
        const unsigned duration = unit_ms * step.beats;
        if (elapsed_ms < duration) {
            out->step_id = (uint32_t)(i + 1u);
            if (elapsed_ms >= duration - NOTE_REST_MS) {
                return true;
            }
            const unsigned degree = (unsigned)(step.key % SC_CHORD_COUNT);
            const unsigned octave = (unsigned)(step.key / SC_CHORD_COUNT);
            uint8_t root = 60u;
            (void)sc_chord_root_note((sc_chord_t)degree, &root);
            out->chord = (int8_t)degree;
            out->string_active[0] = true;
            out->notes[0] = (uint8_t)(root + 12u * octave);
            out->velocities[0] = NOTE_DEFAULT_VEL;
            return true;
        }
        elapsed_ms -= duration;
    }
    out->done = true;
    return false;
}

static bool eval_chord_song(uint32_t elapsed_ms, sc_jingle_frame_t *out)
{
    const size_t count = sizeof(k_merry_chords) / sizeof(k_merry_chords[0]);
    const unsigned unit_ms = k_songs[SC_JINGLE_SONG_MERRY_CHORDS].unit_ms;
    for (size_t i = 0; i < count; ++i) {
        const chord_step_t step = k_merry_chords[i];
        const unsigned duration = unit_ms * step.beats;
        if (elapsed_ms < duration) {
            out->step_id = (uint32_t)(i + 1u);
            out->chord = (int8_t)step.chord;
            out->quality = (sc_quality_t)step.quality;
            if (elapsed_ms >= duration - CHORD_REST_MS) {
                return true;
            }
            uint8_t strings[SC_CHORD_STRING_COUNT];
            (void)sc_chord_strings_ex((sc_chord_t)step.chord, (sc_quality_t)step.quality, 0, strings);
            for (size_t s = 0; s < SC_CHORD_TRIAD_SIZE; ++s) {
                out->string_active[s] = true;
                out->notes[s] = strings[s];
                out->velocities[s] = step.velocity;
            }
            return true;
        }
        elapsed_ms -= duration;
    }
    out->done = true;
    return false;
}

static bool eval_strum_song(uint32_t elapsed_ms, sc_jingle_frame_t *out)
{
    const size_t count = sizeof(k_jingle_strum) / sizeof(k_jingle_strum[0]);
    const unsigned unit_ms = k_songs[SC_JINGLE_SONG_JINGLE_STRUM].unit_ms;
    for (size_t i = 0; i < count; ++i) {
        const strum_step_t step = k_jingle_strum[i];
        const unsigned duration = unit_ms * step.beats;
        if (elapsed_ms < duration) {
            out->step_id = (uint32_t)(i + 1u);
            out->chord = (int8_t)step.chord;
            out->quality = (sc_quality_t)step.quality;
            if (elapsed_ms >= duration - STRUM_REST_MS) {
                return true;
            }
            uint8_t strings[SC_CHORD_STRING_COUNT];
            (void)sc_chord_strings_ex((sc_chord_t)step.chord, (sc_quality_t)step.quality, 0, strings);
            const size_t launched = (size_t)(elapsed_ms / STRUM_CASCADE_MS) + 1u;
            const size_t n = (launched > SC_CHORD_STRING_COUNT) ? SC_CHORD_STRING_COUNT : launched;
            for (size_t k = 0; k < n; ++k) {
                const size_t s = step.up ? (SC_CHORD_STRING_COUNT - 1u - k) : k;
                out->string_active[s] = true;
                out->notes[s] = strings[s];
                out->velocities[s] = step.velocity;
            }
            return true;
        }
        elapsed_ms -= duration;
    }
    out->done = true;
    return false;
}

bool sc_jingle_eval(unsigned song, uint32_t elapsed_ms, sc_jingle_frame_t *out)
{
    if (out == NULL) {
        return false;
    }
    if (song >= SC_JINGLE_COUNT) {
        reset_frame(out, SC_JINGLE_STYLE_NOTE, true);
        return false;
    }
    reset_frame(out, k_songs[song].style, false);
    switch (song) {
    case SC_JINGLE_SONG_SILENT_NIGHT: return eval_note_song(elapsed_ms, out);
    case SC_JINGLE_SONG_MERRY_CHORDS: return eval_chord_song(elapsed_ms, out);
    default: return eval_strum_song(elapsed_ms, out);
    }
}

sc_jingle_style_t sc_jingle_style(unsigned song)
{
    if (song >= SC_JINGLE_COUNT) {
        return SC_JINGLE_STYLE_NOTE;
    }
    return k_songs[song].style;
}

unsigned sc_jingle_song_for_mode(sc_mode_t mode)
{
    switch (mode) {
    case SC_MODE_NOTE: return SC_JINGLE_SONG_SILENT_NIGHT;
    case SC_MODE_STRUM: return SC_JINGLE_SONG_JINGLE_STRUM;
    default: return SC_JINGLE_SONG_MERRY_CHORDS;
    }
}

int sc_jingle_key_at(unsigned song, uint32_t elapsed_ms, unsigned *octave)
{
    if (octave != NULL) {
        *octave = 0u;
    }
    sc_jingle_frame_t frame;
    if (!sc_jingle_eval(song, elapsed_ms, &frame)) {
        return SC_JINGLE_DONE;
    }
    bool any = false;
    for (size_t i = 0; i < SC_CHORD_STRING_COUNT; ++i) {
        if (frame.string_active[i]) {
            any = true;
            break;
        }
    }
    if (!any || frame.chord < 0) {
        return SC_JINGLE_REST;
    }
    if (octave != NULL && song == SC_JINGLE_SONG_SILENT_NIGHT) {
        uint8_t root = 60u;
        (void)sc_chord_root_note((sc_chord_t)frame.chord, &root);
        *octave = (frame.notes[0] >= (uint8_t)(root + 12u)) ? 1u : 0u;
    }
    return (int)frame.chord;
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
    return k_songs[song].name;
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
