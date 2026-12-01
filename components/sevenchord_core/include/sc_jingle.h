#ifndef SC_JINGLE_H
#define SC_JINGLE_H
#include "sevenchord_core.h"
#define SC_JINGLE_COUNT 2u
#define SC_JINGLE_REST (-1)
#define SC_JINGLE_DONE (-2)
/* Returns a natural key, an articulation gap or the end of the score. */
int sc_jingle_key_at(unsigned song, uint32_t elapsed_ms, unsigned *octave);
int sc_jingle_at(unsigned song, uint32_t elapsed_ms);
#endif
