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

#define NOTE_REST_MS 15u
#define CHORD_REST_MS 10u
#define STRUM_REST_MS 10u
#define STRUM_CASCADE_MS 38u
#define NOTE_DEFAULT_VEL 100u

/* Gentle per-string velocity taper for 6-string guitar strums so upper-octave treble strings
 * shimmer softly without overpowering the warm lower triad on small speakers. */
static const uint8_t k_strum_vel_pct[SC_CHORD_STRING_COUNT] = {100u, 95u, 88u, 76u, 66u, 58u};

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

/* Song 1 (Modo Acorde): "All I Want for Christmas Is You" (Mariah Carey) in G major (~150 BPM,
 * unit = 200 ms = 1 eighth-note) verified against official sheet music / Cifra Club:
 *   Intro:   G -> Em -> C -> D
 *   Verse 1: G (G/B) -> C -> Cm ("I don't want a lot for Christmas...")
 *   Chorus:  G -> B (B7) -> Em -> Cm -> G -> E (E7) -> Am -> D
 *   Tag:     G -> Em -> C -> D -> G ("All I want for Christmas is... You!") */
static const chord_step_t k_all_i_want_chords[] = {
    /* Intro (sinos/piano): G -> Em -> C -> D */
    {SC_CHORD_G, SC_QUALITY_MAJOR, 4, 96},
    {SC_CHORD_E, SC_QUALITY_MINOR, 4, 90},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 4, 94},
    {SC_CHORD_D, SC_QUALITY_MAJOR, 4, 98},
    /* Verso 1: G -> G (G/B) -> C -> Cm ("I don't want a lot for Christmas...") */
    {SC_CHORD_G, SC_QUALITY_MAJOR, 4, 100},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 4, 86},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 4, 102},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 4, 88},
    {SC_CHORD_C, SC_QUALITY_MINOR, 4, 100},
    {SC_CHORD_C, SC_QUALITY_MINOR, 4, 86},
    /* Refrao: G -> B -> Em -> Cm | G -> E -> Am -> D */
    {SC_CHORD_G, SC_QUALITY_MAJOR, 4, 104},
    {SC_CHORD_B, SC_QUALITY_MAJOR, 4, 100},
    {SC_CHORD_E, SC_QUALITY_MINOR, 4, 96},
    {SC_CHORD_C, SC_QUALITY_MINOR, 4, 102},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 4, 104},
    {SC_CHORD_E, SC_QUALITY_MAJOR, 4, 98},
    {SC_CHORD_A, SC_QUALITY_MINOR, 4, 96},
    {SC_CHORD_D, SC_QUALITY_MAJOR, 4, 104},
    /* Fechamento ("You, baby!"): G -> Em -> C -> D -> G */
    {SC_CHORD_G, SC_QUALITY_MAJOR, 4, 106},
    {SC_CHORD_E, SC_QUALITY_MINOR, 4, 96},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 4, 102},
    {SC_CHORD_D, SC_QUALITY_MAJOR, 4, 106},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 8, 110},
};

/* Song 2 (Modo Palhetada / Violao): "Last Christmas" (Wham!) in C major (acoustic capo-2 chart:
 * C -> Am -> Dm -> G, 2 full bars per chord at exact 108 BPM -> unit = 278 ms = 1 eighth-note),
 * soft acoustic strumming (Bar A: D D U D U, Bar B: D D U D U) across all 6 strings. */
static const strum_step_t k_last_christmas_strum[] = {
    /* C (2 compassos): "Last Christmas, I gave you my heart..." */
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 3, 98},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 1, 80},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 2, 72},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 1, 84},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 1, 70},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 94},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 2, 84},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 2, 74},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 1, 82},
    {SC_CHORD_C, SC_QUALITY_MAJOR, 1, 1, 70},
    /* Am (2 compassos): "...but the very next day, you gave it away..." */
    {SC_CHORD_A, SC_QUALITY_MINOR, 0, 3, 96},
    {SC_CHORD_A, SC_QUALITY_MINOR, 0, 1, 78},
    {SC_CHORD_A, SC_QUALITY_MINOR, 1, 2, 70},
    {SC_CHORD_A, SC_QUALITY_MINOR, 0, 1, 82},
    {SC_CHORD_A, SC_QUALITY_MINOR, 1, 1, 68},
    {SC_CHORD_A, SC_QUALITY_MINOR, 0, 2, 92},
    {SC_CHORD_A, SC_QUALITY_MINOR, 0, 2, 82},
    {SC_CHORD_A, SC_QUALITY_MINOR, 1, 2, 72},
    {SC_CHORD_A, SC_QUALITY_MINOR, 0, 1, 80},
    {SC_CHORD_A, SC_QUALITY_MINOR, 1, 1, 68},
    /* Dm (2 compassos): "...this year, to save me from tears..." */
    {SC_CHORD_D, SC_QUALITY_MINOR, 0, 3, 96},
    {SC_CHORD_D, SC_QUALITY_MINOR, 0, 1, 78},
    {SC_CHORD_D, SC_QUALITY_MINOR, 1, 2, 70},
    {SC_CHORD_D, SC_QUALITY_MINOR, 0, 1, 82},
    {SC_CHORD_D, SC_QUALITY_MINOR, 1, 1, 68},
    {SC_CHORD_D, SC_QUALITY_MINOR, 0, 2, 92},
    {SC_CHORD_D, SC_QUALITY_MINOR, 0, 2, 82},
    {SC_CHORD_D, SC_QUALITY_MINOR, 1, 2, 72},
    {SC_CHORD_D, SC_QUALITY_MINOR, 0, 1, 80},
    {SC_CHORD_D, SC_QUALITY_MINOR, 1, 1, 68},
    /* G (2 compassos): "...I'll give it to someone special" */
    {SC_CHORD_G, SC_QUALITY_MAJOR, 0, 3, 98},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 0, 1, 80},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 1, 2, 72},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 0, 1, 84},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 1, 1, 70},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 0, 2, 94},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 0, 2, 84},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 1, 2, 74},
    {SC_CHORD_G, SC_QUALITY_MAJOR, 0, 2, 88},
    /* Resolucao suave final em C */
    {SC_CHORD_C, SC_QUALITY_MAJOR, 0, 6, 102},
};

static const struct {
    const char *name;
    sc_jingle_style_t style;
    unsigned unit_ms;
} k_songs[SC_JINGLE_COUNT] = {
    {"Noite Feliz", SC_JINGLE_STYLE_NOTE, 175u},
    {"All I Want for Christmas Is You", SC_JINGLE_STYLE_CHORD, 200u},
    {"Last Christmas", SC_JINGLE_STYLE_STRUM, 278u},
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
    const size_t count = sizeof(k_all_i_want_chords) / sizeof(k_all_i_want_chords[0]);
    const unsigned unit_ms = k_songs[SC_JINGLE_SONG_ALL_I_WANT].unit_ms;
    for (size_t i = 0; i < count; ++i) {
        const chord_step_t step = k_all_i_want_chords[i];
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
    const size_t count = sizeof(k_last_christmas_strum) / sizeof(k_last_christmas_strum[0]);
    const unsigned unit_ms = k_songs[SC_JINGLE_SONG_LAST_CHRISTMAS].unit_ms;
    for (size_t i = 0; i < count; ++i) {
        const strum_step_t step = k_last_christmas_strum[i];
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
                const uint8_t tapered = (uint8_t)(((unsigned)step.velocity * (unsigned)k_strum_vel_pct[s]) / 100u);
                out->string_active[s] = true;
                out->notes[s] = strings[s];
                out->velocities[s] = tapered;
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
    case SC_JINGLE_SONG_ALL_I_WANT: return eval_chord_song(elapsed_ms, out);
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
    case SC_MODE_STRUM: return SC_JINGLE_SONG_LAST_CHRISTMAS;
    default: return SC_JINGLE_SONG_ALL_I_WANT;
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
