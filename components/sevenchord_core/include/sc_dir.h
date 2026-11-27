/*
 * Joystick direction: combines the two axis selections (sc_xsel on X and on Y) into one of
 * five positions. Pure logic.
 *
 * Axis convention (the same as the strum detector): on X a negative selection is LEFT and a
 * positive one RIGHT; on Y a negative selection is UP and a positive one DOWN (a high ADC
 * reading is "down"). A joystick mounted the other way round is fixed with the `invert`
 * option of the axis selector, not here.
 */
#ifndef SC_DIR_H
#define SC_DIR_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SC_DIR_CENTER = 0,
    SC_DIR_UP,
    SC_DIR_DOWN,
    SC_DIR_LEFT,
    SC_DIR_RIGHT,
    SC_DIR_COUNT /**< Number of positions; not a valid one. */
} sc_dir_t;

bool sc_dir_valid(sc_dir_t dir);

/**
 * @param prev  The previous position (an invalid value is treated as the centre).
 * @param xs    X-axis selection: < 0 left, 0 centre, > 0 right.
 * @param ys    Y-axis selection: < 0 up, 0 centre, > 0 down.
 *
 * With only one axis out of the centre that axis decides. On a diagonal the position already
 * chosen is kept (so a drifting stick does not flip), otherwise the vertical axis wins.
 */
sc_dir_t sc_dir_combine(sc_dir_t prev, int8_t xs, int8_t ys);

#ifdef __cplusplus
}
#endif

#endif /* SC_DIR_H */
