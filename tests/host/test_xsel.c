#include <stdint.h>
#include <stdio.h>

#include "sc_xsel.h"
#include "test_util.h"

static sc_xsel_config_t cfg(void)
{
    const sc_xsel_config_t c = {.center = 1870, .threshold = 1000, .hysteresis = 200, .confirm = 3, .invert = false};
    return c;
}

/* Feed the same raw value n times; return how many times the selection changed. */
static int feed(sc_xsel_t *x, uint16_t raw, int n, int8_t *last)
{
    int changes = 0;
    for (int i = 0; i < n; i++) {
        int8_t s = 0;
        if (sc_xsel_update(x, raw, &s)) {
            changes++;
            *last = s;
        }
    }
    return changes;
}

static void test_validate(void)
{
    sc_xsel_config_t c = cfg();
    CHECK(sc_xsel_config_validate(&c) == SC_OK);
    CHECK(sc_xsel_config_validate(NULL) == SC_ERR_INVALID_ARG);

    c = cfg();
    c.threshold = 0;
    CHECK(sc_xsel_config_validate(&c) == SC_ERR_INVALID_ARG);
    c = cfg();
    c.hysteresis = c.threshold; /* must be smaller than the threshold */
    CHECK(sc_xsel_config_validate(&c) == SC_ERR_INVALID_ARG);
    c = cfg();
    c.confirm = 0;
    CHECK(sc_xsel_config_validate(&c) == SC_ERR_INVALID_ARG);
    c = cfg();
    c.center = 500; /* the low zone would be unreachable (center < threshold) */
    CHECK(sc_xsel_config_validate(&c) == SC_ERR_INVALID_ARG);
    c = cfg();
    c.center = 3500; /* and so would the high one */
    CHECK(sc_xsel_config_validate(&c) == SC_ERR_INVALID_ARG);

    sc_xsel_t x;
    c = cfg();
    c.threshold = 0;
    CHECK(sc_xsel_init(&x, &c) == SC_ERR_INVALID_ARG);
    CHECK(sc_xsel_init(NULL, &c) == SC_ERR_INVALID_ARG);
}

static void test_idle_never_changes(void)
{
    sc_xsel_config_t c = cfg();
    sc_xsel_t x;
    int8_t last = 99;
    CHECK(sc_xsel_init(&x, &c) == SC_OK);
    CHECK(sc_xsel_state(&x) == 0);
    for (uint16_t v = 1870 - 900; v <= 1870 + 900; v += 25) { /* noise inside the dead zone */
        CHECK(feed(&x, v, 5, &last) == 0);
    }
    CHECK(sc_xsel_state(&x) == 0 && last == 99);
}

static void test_confirmation_and_directions(void)
{
    sc_xsel_config_t c = cfg();
    sc_xsel_t x;
    int8_t last = 99;
    sc_xsel_init(&x, &c);

    CHECK(feed(&x, 4095, 2, &last) == 0); /* needs 3 samples in a row */
    CHECK(sc_xsel_state(&x) == 0);
    CHECK(feed(&x, 4095, 1, &last) == 1 && last == +1 && sc_xsel_state(&x) == +1);
    CHECK(feed(&x, 4095, 50, &last) == 0); /* holding does not repeat */

    CHECK(feed(&x, 1870, 3, &last) == 1 && last == 0); /* back to the centre */
    CHECK(feed(&x, 0, 3, &last) == 1 && last == -1 && sc_xsel_state(&x) == -1);
}

static void test_single_outlier_is_ignored(void)
{
    sc_xsel_config_t c = cfg();
    sc_xsel_t x;
    int8_t last = 99;
    sc_xsel_init(&x, &c);
    for (int i = 0; i < 20; i++) {
        CHECK(feed(&x, 4095, 1, &last) == 0); /* one spike ... */
        CHECK(feed(&x, 1870, 2, &last) == 0); /* ... followed by the centre */
    }
    CHECK(sc_xsel_state(&x) == 0);
}

static void test_hysteresis(void)
{
    sc_xsel_config_t c = cfg();
    sc_xsel_t x;
    int8_t last = 99;
    sc_xsel_init(&x, &c);
    feed(&x, 1870 + 1000, 3, &last); /* exactly the threshold: high */
    CHECK(sc_xsel_state(&x) == +1);
    CHECK(feed(&x, 1870 + 1000 - 199, 10, &last) == 0); /* still inside the hysteresis band */
    CHECK(sc_xsel_state(&x) == +1);
    CHECK(feed(&x, 1870 + 1000 - 201, 3, &last) == 1 && last == 0); /* below threshold - hysteresis */

    feed(&x, 1870 - 1000, 3, &last);
    CHECK(sc_xsel_state(&x) == -1);
    CHECK(feed(&x, 1870 - 1000 + 199, 10, &last) == 0);
    CHECK(feed(&x, 1870 - 1000 + 201, 3, &last) == 1 && last == 0);
}

static void test_direct_swing_between_sides(void)
{
    sc_xsel_config_t c = cfg();
    sc_xsel_t x;
    int8_t last = 99;
    sc_xsel_init(&x, &c);
    feed(&x, 4095, 3, &last);
    CHECK(sc_xsel_state(&x) == +1);
    CHECK(feed(&x, 0, 3, &last) == 1 && last == -1); /* straight to the other side */
    CHECK(feed(&x, 4095, 3, &last) == 1 && last == +1);
}

static void test_invert_and_clamp(void)
{
    sc_xsel_config_t c = cfg();
    c.invert = true;
    sc_xsel_t x;
    int8_t last = 99;
    sc_xsel_init(&x, &c);
    feed(&x, 4095, 3, &last);
    CHECK(last == -1 && sc_xsel_state(&x) == -1); /* a high reading is the negative side */
    feed(&x, 1870, 3, &last);
    feed(&x, 0, 3, &last);
    CHECK(last == +1);

    sc_xsel_t y;
    c = cfg();
    sc_xsel_init(&y, &c);
    feed(&y, 60000, 3, &last); /* out-of-range readings are clamped to 4095 */
    CHECK(sc_xsel_state(&y) == +1);

    CHECK(!sc_xsel_update(NULL, 100, &last));
    CHECK(sc_xsel_state(NULL) == 0);
}

int main(void)
{
    test_validate();
    test_idle_never_changes();
    test_confirmation_and_directions();
    test_single_outlier_is_ignored();
    test_hysteresis();
    test_direct_swing_between_sides();
    test_invert_and_clamp();

    TEST_FINISH();
}
