#ifndef SC_LIVE_VIEW_H
#define SC_LIVE_VIEW_H

#include <stdbool.h>

#include "esp_err.h"
#include "sc_engine.h"

esp_err_t sc_live_view_start(void);
void sc_live_view_engine(const sc_engine_t *engine, int jingle_song, bool jingle_repeat);
void sc_live_view_pitch(int note);

#endif /* SC_LIVE_VIEW_H */
