#ifndef SC_JINGLE_H
#define SC_JINGLE_H

#include <stdint.h>

#include "sevenchord_core.h"

#define SC_JINGLE_COUNT 2u
#define SC_JINGLE_REST (-1)
#define SC_JINGLE_DONE (-2)

/* Returns a natural key (0..SC_CHORD_COUNT-1), SC_JINGLE_REST during the articulation gap, or
 * SC_JINGLE_DONE after the end of the score. When octave is non-NULL, writes the octave offset
 * (0 or 1; 0 on rest/done). */
int sc_jingle_key_at(unsigned song, uint32_t elapsed_ms, unsigned *octave);
int sc_jingle_at(unsigned song, uint32_t elapsed_ms);

#endif /* SC_JINGLE_H */
