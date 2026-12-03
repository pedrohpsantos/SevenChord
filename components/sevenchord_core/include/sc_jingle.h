#ifndef SC_JINGLE_H
#define SC_JINGLE_H

#include <stdbool.h>
#include <stdint.h>

#include "sc_engine.h"
#include "sevenchord_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SC_JINGLE_COUNT 3u
#define SC_JINGLE_REST (-1)
#define SC_JINGLE_DONE (-2)

typedef enum {
    SC_JINGLE_SONG_SILENT_NIGHT = 0,   /**< Note mode: Noite Feliz (monophonic melody). */
    SC_JINGLE_SONG_ALL_I_WANT = 1,     /**< Chord mode: All I Want for Christmas Is You (3-note simultaneous triads). */
    SC_JINGLE_SONG_LAST_CHRISTMAS = 2, /**< Strum mode: Last Christmas (6-string acoustic guitar strumming). */
    SC_JINGLE_SONG_MERRY_CHORDS = 1,   /**< Backward-compatible alias for song 1 (Chord mode). */
    SC_JINGLE_SONG_JINGLE_STRUM = 2,   /**< Backward-compatible alias for song 2 (Strum mode). */
} sc_jingle_song_t;

typedef enum {
    SC_JINGLE_STYLE_NOTE = 0,  /**< Single melody note (SC_MODE_NOTE). */
    SC_JINGLE_STYLE_CHORD = 1, /**< Simultaneous 3-note triad (SC_MODE_BUTTON). */
    SC_JINGLE_STYLE_STRUM = 2, /**< Cascading 6-string guitar strum down or up (SC_MODE_STRUM). */
} sc_jingle_style_t;

typedef struct {
    bool done;
    sc_jingle_style_t style;
    int8_t chord;
    sc_quality_t quality;
    int8_t shift;
    uint8_t notes[SC_CHORD_STRING_COUNT];
    uint8_t velocities[SC_CHORD_STRING_COUNT];
    bool string_active[SC_CHORD_STRING_COUNT];
    uint32_t step_id;
} sc_jingle_frame_t;

typedef enum {
    SC_JINGLE_CMD_STOP = 0,
    SC_JINGLE_CMD_PLAY,
    SC_JINGLE_CMD_SET_REPEAT,
} sc_jingle_cmd_type_t;

typedef struct {
    sc_jingle_cmd_type_t type;
    uint8_t song;
    bool repeat;
} sc_jingle_cmd_t;

/* Evaluate any jingle at absolute musical time elapsed_ms. On invalid song or after the end of the
 * score, sets out->done = true and leaves all strings inactive. Returns true while active/resting
 * and false when out == NULL or the score has finished. */
bool sc_jingle_eval(unsigned song, uint32_t elapsed_ms, sc_jingle_frame_t *out);

/* Returns the style of a valid song index (defaults to SC_JINGLE_STYLE_NOTE if out of range). */
sc_jingle_style_t sc_jingle_style(unsigned song);

/* Maps an instrument mode to its dedicated Christmas jingle (NOTE -> 0, BUTTON -> 1, STRUM -> 2). */
unsigned sc_jingle_song_for_mode(sc_mode_t mode);

/* Legacy monophonic helpers (song 0 returns melody key and octave; chord/strum songs return chord
 * root with octave 0). Returns SC_JINGLE_REST during articulation gaps or SC_JINGLE_DONE at end. */
int sc_jingle_key_at(unsigned song, uint32_t elapsed_ms, unsigned *octave);
int sc_jingle_at(unsigned song, uint32_t elapsed_ms);

/* Static display name for a valid song index, or NULL if out of range. */
const char *sc_jingle_name(unsigned song);

/* Parse a USB/BLE live-view jingle control line:
 *   "~J -1 <0|1>"         -> SC_JINGLE_CMD_STOP
 *   "~J <song> <0|1>"     -> SC_JINGLE_CMD_PLAY (song in 0..SC_JINGLE_COUNT-1)
 *   "~R <0|1>"            -> SC_JINGLE_CMD_SET_REPEAT
 * Trailing CR/LF are accepted. Returns false and leaves @p out untouched on any invalid line. */
bool sc_jingle_parse_cmd(const char *line, sc_jingle_cmd_t *out);

#ifdef __cplusplus
}
#endif

#endif /* SC_JINGLE_H */
