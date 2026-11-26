#include <stdint.h>
#include <stdio.h>

#include "sc_debounce.h"
#include "sc_hit.h"
#include "test_util.h"

/* ---- debounce ---- */

static void test_debounce_requires_stable_samples(void)
{
    sc_debounce_t d;
    sc_debounce_init(&d, true, 5); /* idle level high (pull-up) */
    CHECK(d.stable && sc_debounce_idle(&d));
    for (int i = 0; i < 4; i++) {
        CHECK(!sc_debounce_update(&d, false));
        CHECK(d.stable && !sc_debounce_idle(&d));
    }
    CHECK(sc_debounce_update(&d, false)); /* the 5th equal sample commits */
    CHECK(!d.stable);
    CHECK(sc_debounce_idle(&d));
    for (int i = 0; i < 100; i++) {
        CHECK(!sc_debounce_update(&d, false)); /* no repeated events while held */
    }
}

static void test_debounce_rejects_bounces(void)
{
    sc_debounce_t d;
    sc_debounce_init(&d, true, 5);
    /* A contact that chatters never gets 5 equal samples in a row. */
    int changes = 0;
    for (int i = 0; i < 1000; i++) {
        const bool raw = ((i / 3) & 1) != 0 ? false : true; /* flips every 3 samples */
        changes += sc_debounce_update(&d, raw) ? 1 : 0;
    }
    CHECK(changes == 0 && d.stable);
    CHECK(!sc_debounce_update(&d, true)); /* settle back to the stable level first */
    /* A bounce of 4 low samples followed by high is ignored; the count restarts. */
    for (int i = 0; i < 4; i++) {
        CHECK(!sc_debounce_update(&d, false));
    }
    CHECK(!sc_debounce_update(&d, true));
    CHECK(sc_debounce_idle(&d) && d.stable);
    for (int i = 0; i < 4; i++) {
        CHECK(!sc_debounce_update(&d, false));
    }
    CHECK(sc_debounce_update(&d, false));
}

static void test_debounce_press_release_sequence(void)
{
    sc_debounce_t d;
    sc_debounce_init(&d, true, 3);
    int presses = 0, releases = 0;
    const bool script[] = {true, false, true, false, false, false, false, true, false, true,
                           true,  true,  true,  true,  false, true,  true,  true};
    for (size_t i = 0; i < sizeof(script) / sizeof(script[0]); i++) {
        if (sc_debounce_update(&d, script[i])) {
            if (d.stable) {
                releases++;
            } else {
                presses++;
            }
        }
    }
    CHECK(presses == 1 && releases == 1);
}

static void test_debounce_threshold_edges(void)
{
    sc_debounce_t d;
    sc_debounce_init(&d, false, 0); /* 0 is raised to 1 */
    CHECK(d.threshold == 1);
    CHECK(sc_debounce_update(&d, true) && d.stable);
    sc_debounce_init(&d, true, 255);
    for (int i = 0; i < 254; i++) {
        CHECK(!sc_debounce_update(&d, false));
    }
    CHECK(sc_debounce_update(&d, false));
    sc_debounce_init(NULL, true, 5);
    CHECK(!sc_debounce_update(NULL, true));
    CHECK(sc_debounce_idle(NULL));
}

/* ---- hit ---- */

static sc_hit_config_t cfg(void)
{
    sc_hit_config_t c = sc_hit_default_config();
    c.threshold = 1000;
    c.peak_max = 5000;
    c.peak_window_ms = 5;
    c.refractory_ms = 30;
    c.vel_min = 20;
    c.vel_max = 120;
    return c;
}

static void test_hit_config_validation(void)
{
    sc_hit_t h;
    sc_hit_config_t c = cfg();
    CHECK(sc_hit_init(&h, &c) == SC_OK);
    CHECK(sc_hit_init(NULL, &c) == SC_ERR_INVALID_ARG);
    CHECK(sc_hit_init(&h, NULL) == SC_ERR_INVALID_ARG);
    sc_hit_config_t bad = c;
    bad.threshold = 0;
    CHECK(sc_hit_init(&h, &bad) == SC_ERR_INVALID_ARG);
    bad = c;
    bad.peak_max = bad.threshold;
    CHECK(sc_hit_init(&h, &bad) == SC_ERR_INVALID_ARG);
    bad = c;
    bad.peak_window_ms = 0;
    CHECK(sc_hit_init(&h, &bad) == SC_ERR_INVALID_ARG);
    bad = c;
    bad.refractory_ms = 0;
    CHECK(sc_hit_init(&h, &bad) == SC_ERR_INVALID_ARG);
    bad = c;
    bad.vel_min = 0;
    CHECK(sc_hit_init(&h, &bad) == SC_ERR_INVALID_ARG);
    bad = c;
    bad.vel_max = 128;
    CHECK(sc_hit_init(&h, &bad) == SC_ERR_INVALID_ARG);
}

static void test_hit_velocity_mapping(void)
{
    const sc_hit_config_t c = cfg();
    CHECK(sc_hit_velocity(&c, 0) == 20);
    CHECK(sc_hit_velocity(&c, 1000) == 20);
    CHECK(sc_hit_velocity(&c, 5000) == 120);
    CHECK(sc_hit_velocity(&c, 4000000000u) == 120);
    CHECK(sc_hit_velocity(&c, 3000) == 70); /* halfway */
    uint8_t prev = 0;
    for (uint32_t d = 0; d <= 6000; d += 50) {
        const uint8_t v = sc_hit_velocity(&c, d);
        CHECK(v >= 20 && v <= 120 && v >= prev);
        prev = v;
    }
    CHECK(sc_hit_velocity(NULL, 3000) == 1);
}

static void test_hit_fires_after_window_with_peak(void)
{
    sc_hit_t h;
    sc_hit_config_t c = cfg();
    CHECK(sc_hit_init(&h, &c) == SC_OK);
    uint8_t v = 0;
    /* Quiet: nothing. */
    for (uint32_t t = 0; t < 100; t++) {
        CHECK(!sc_hit_update(&h, 300, t, &v));
    }
    /* A spike: crossing at t=100, peak 4000 at t=102, fires at t=105. */
    CHECK(!sc_hit_update(&h, 1200, 100, &v));
    CHECK(!sc_hit_update(&h, 2500, 101, &v));
    CHECK(!sc_hit_update(&h, 4000, 102, &v));
    CHECK(!sc_hit_update(&h, 1800, 103, &v));
    CHECK(!sc_hit_update(&h, 900, 104, &v));
    CHECK(sc_hit_update(&h, 500, 105, &v));
    CHECK(v == sc_hit_velocity(&c, 4000));
}

static void test_hit_refractory_and_rearm(void)
{
    sc_hit_t h;
    sc_hit_config_t c = cfg();
    CHECK(sc_hit_init(&h, &c) == SC_OK);
    uint8_t v;
    int fired = 0;
    /* Ringing after the impact: repeated large values inside the refractory period. */
    for (uint32_t t = 0; t < 30; t++) {
        fired += sc_hit_update(&h, 3000, 1000 + t, &v) ? 1 : 0;
    }
    CHECK(fired == 1); /* fired at t=1005; the ringing until 1035 is ignored */
    fired = 0;
    for (uint32_t t = 1035; t < 1100; t++) {
        fired += sc_hit_update(&h, 3000, t, &v) ? 1 : 0;
    }
    CHECK(fired >= 1); /* armed again once the refractory time has passed */
}

static void test_hit_ignores_sub_threshold_noise(void)
{
    sc_hit_t h;
    sc_hit_config_t c = cfg();
    CHECK(sc_hit_init(&h, &c) == SC_OK);
    uint8_t v;
    for (uint32_t t = 0; t < 10000; t++) {
        CHECK(!sc_hit_update(&h, 999, t, &v));
    }
    CHECK(!sc_hit_update(NULL, 5000, 0, &v));
    CHECK(!sc_hit_update(&h, 5000, 0, NULL));
}

static void test_hit_clock_wraparound(void)
{
    sc_hit_t h;
    sc_hit_config_t c = cfg();
    CHECK(sc_hit_init(&h, &c) == SC_OK);
    uint8_t v;
    const uint32_t t0 = UINT32_MAX - 2u;
    CHECK(!sc_hit_update(&h, 2000, t0, &v));
    CHECK(!sc_hit_update(&h, 2000, t0 + 1u, &v));
    CHECK(!sc_hit_update(&h, 2000, t0 + 2u, &v));
    CHECK(!sc_hit_update(&h, 2000, t0 + 3u, &v)); /* wraps to 0 */
    CHECK(!sc_hit_update(&h, 2000, t0 + 4u, &v));
    CHECK(sc_hit_update(&h, 2000, t0 + 5u, &v));
}

static void test_digital_trigger_refractory(void)
{
    sc_hit_t h;
    sc_hit_config_t c = cfg();
    CHECK(sc_hit_init(&h, &c) == SC_OK);
    CHECK(sc_hit_trigger(&h, 0)); /* a hit at t = 0 is accepted */
    CHECK(!sc_hit_trigger(&h, 10));
    CHECK(!sc_hit_trigger(&h, 29));
    CHECK(sc_hit_trigger(&h, 30));
    CHECK(!sc_hit_trigger(NULL, 0));
    /* Wrap-around of the refractory timing. */
    CHECK(sc_hit_trigger(&h, UINT32_MAX - 10u));
    CHECK(!sc_hit_trigger(&h, UINT32_MAX));
    CHECK(sc_hit_trigger(&h, 25u));
}

int main(void)
{
    test_debounce_requires_stable_samples();
    test_debounce_rejects_bounces();
    test_debounce_press_release_sequence();
    test_debounce_threshold_edges();
    test_hit_config_validation();
    test_hit_velocity_mapping();
    test_hit_fires_after_window_with_peak();
    test_hit_refractory_and_rearm();
    test_hit_ignores_sub_threshold_noise();
    test_hit_clock_wraparound();
    test_digital_trigger_refractory();

    TEST_FINISH();
}
