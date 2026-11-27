#include <stdint.h>
#include <stdio.h>

#include "sc_dir.h"
#include "test_util.h"

static void test_single_axis(void)
{
    CHECK(sc_dir_combine(SC_DIR_CENTER, 0, 0) == SC_DIR_CENTER);
    CHECK(sc_dir_combine(SC_DIR_CENTER, -1, 0) == SC_DIR_LEFT);
    CHECK(sc_dir_combine(SC_DIR_CENTER, +1, 0) == SC_DIR_RIGHT);
    CHECK(sc_dir_combine(SC_DIR_CENTER, 0, -1) == SC_DIR_UP);
    CHECK(sc_dir_combine(SC_DIR_CENTER, 0, +1) == SC_DIR_DOWN);
}

static void test_diagonal_keeps_what_was_chosen_first(void)
{
    /* Already pushing up and the stick drifts right: stay on up. */
    CHECK(sc_dir_combine(SC_DIR_UP, +1, -1) == SC_DIR_UP);
    /* Already pushing right and it drifts down: stay on right. */
    CHECK(sc_dir_combine(SC_DIR_RIGHT, +1, +1) == SC_DIR_RIGHT);
    CHECK(sc_dir_combine(SC_DIR_LEFT, -1, -1) == SC_DIR_LEFT);
    CHECK(sc_dir_combine(SC_DIR_DOWN, -1, +1) == SC_DIR_DOWN);
    /* Arriving at a diagonal from the centre: the vertical axis wins. */
    CHECK(sc_dir_combine(SC_DIR_CENTER, +1, +1) == SC_DIR_DOWN);
    CHECK(sc_dir_combine(SC_DIR_CENTER, -1, -1) == SC_DIR_UP);
    /* The previous direction is not one of the two active ones: vertical wins as well. */
    CHECK(sc_dir_combine(SC_DIR_LEFT, +1, -1) == SC_DIR_UP);
}

static void test_leaving_a_diagonal(void)
{
    /* One axis returns to the centre: the other one is what remains. */
    CHECK(sc_dir_combine(SC_DIR_UP, +1, 0) == SC_DIR_RIGHT);
    CHECK(sc_dir_combine(SC_DIR_RIGHT, 0, +1) == SC_DIR_DOWN);
    CHECK(sc_dir_combine(SC_DIR_UP, 0, 0) == SC_DIR_CENTER);
}

static void test_invalid_inputs(void)
{
    CHECK(sc_dir_combine((sc_dir_t)99, 0, 0) == SC_DIR_CENTER);
    CHECK(sc_dir_combine((sc_dir_t)-1, +1, 0) == SC_DIR_RIGHT);
    CHECK(sc_dir_combine(SC_DIR_CENTER, 5, 0) == SC_DIR_RIGHT); /* any positive value counts as +1 */
    CHECK(sc_dir_combine(SC_DIR_CENTER, -5, 0) == SC_DIR_LEFT);
    CHECK(sc_dir_valid(SC_DIR_RIGHT) && !sc_dir_valid(SC_DIR_COUNT) && !sc_dir_valid((sc_dir_t)-1));
}

int main(void)
{
    test_single_axis();
    test_diagonal_keeps_what_was_chosen_first();
    test_leaving_a_diagonal();
    test_invalid_inputs();

    TEST_FINISH();
}
