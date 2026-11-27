#include "sc_dir.h"

bool sc_dir_valid(sc_dir_t dir)
{
    return (unsigned)dir < (unsigned)SC_DIR_COUNT;
}

sc_dir_t sc_dir_combine(sc_dir_t prev, int8_t xs, int8_t ys)
{
    if (!sc_dir_valid(prev)) {
        prev = SC_DIR_CENTER;
    }
    const sc_dir_t horizontal = (xs < 0) ? SC_DIR_LEFT : (xs > 0) ? SC_DIR_RIGHT : SC_DIR_CENTER;
    const sc_dir_t vertical = (ys < 0) ? SC_DIR_UP : (ys > 0) ? SC_DIR_DOWN : SC_DIR_CENTER;

    if (horizontal == SC_DIR_CENTER) {
        return vertical;
    }
    if (vertical == SC_DIR_CENTER) {
        return horizontal;
    }
    /* Diagonal: keep the one already chosen, else the vertical axis wins. */
    return (prev == horizontal) ? horizontal : vertical;
}
