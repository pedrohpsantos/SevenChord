#ifndef SC_JINGLE_H
#define SC_JINGLE_H

#include <stdbool.h>
#include <stdint.h>

#include "sevenchord_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SC_JINGLE_COUNT 1u
#define SC_JINGLE_REST (-1)
#define SC_JINGLE_DONE (-2)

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

/* Returns a natural key (0..SC_CHORD_COUNT-1), SC_JINGLE_REST during the articulation gap, or
 * SC_JINGLE_DONE after the end of the score. When octave is non-NULL, writes the octave offset
 * (0 or 1; 0 on rest/done). */
int sc_jingle_key_at(unsigned song, uint32_t elapsed_ms, unsigned *octave);
int sc_jingle_at(unsigned song, uint32_t elapsed_ms);

/* Static display name for a valid song index, or NULL if out of range. */
const char *sc_jingle_name(unsigned song);

/* Parse a USB live-view jingle control line:
 *   "~J -1 <0|1>"         -> SC_JINGLE_CMD_STOP
 *   "~J <song> <0|1>"     -> SC_JINGLE_CMD_PLAY (song in 0..SC_JINGLE_COUNT-1)
 *   "~R <0|1>"            -> SC_JINGLE_CMD_SET_REPEAT
 * Trailing CR/LF are accepted. Returns false and leaves @p out untouched on any invalid line. */
bool sc_jingle_parse_cmd(const char *line, sc_jingle_cmd_t *out);

#ifdef __cplusplus
}
#endif

#endif /* SC_JINGLE_H */
