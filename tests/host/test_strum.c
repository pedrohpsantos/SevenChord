#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sc_strum.h"
#include "test_util.h"

/* Deterministic geometry used by most tests: center 2048, dead zone 300,
 * hysteresis 60, no filter. Down zone width 291, so the outward thresholds
 * (magnitude) are 360, 651, 942, 1233, 1524, 1815. */
static sc_strum_config_t test_config(void)
{
    sc_strum_config_t cfg = sc_strum_default_config();
    cfg.iir_shift = 0;
    return cfg;
}

typedef struct {
    sc_strum_t st;
    uint32_t now;
    sc_strum_event_t events[64];
    size_t count;
} rig_t;

static void rig_init(rig_t *r, const sc_strum_config_t *cfg, uint16_t first_raw)
{
    memset(r, 0, sizeof(*r));
    CHECK(sc_strum_init(&r->st, cfg) == SC_OK);
    r->now = 1000;
    sc_strum_event_t tmp[SC_STRUM_MAX_EVENTS];
    CHECK(sc_strum_update(&r->st, first_raw, r->now, tmp) == 0);
}

/* Feed one sample, advancing the clock by dt_ms, and append the events. */
static size_t feed(rig_t *r, uint16_t raw, uint32_t dt_ms)
{
    sc_strum_event_t out[SC_STRUM_MAX_EVENTS];
    r->now += dt_ms;
    const size_t n = sc_strum_update(&r->st, raw, r->now, out);
    for (size_t i = 0; i < n && r->count < 64; i++) {
        r->events[r->count++] = out[i];
    }
    return n;
}

/* Move linearly from one raw value to another in steps of at most step codes. */
static void sweep(rig_t *r, int from, int to, int step, uint32_t dt_ms)
{
    int v = from;
    const int dir = (to >= from) ? 1 : -1;
    while (v != to) {
        v += dir * step;
        if ((dir > 0 && v > to) || (dir < 0 && v < to)) {
            v = to;
        }
        feed(r, (uint16_t)v, dt_ms);
    }
}

static void test_config_validation(void)
{
    sc_strum_config_t cfg = sc_strum_default_config();
    CHECK(sc_strum_config_validate(&cfg) == SC_OK);
    CHECK(sc_strum_config_validate(NULL) == SC_ERR_INVALID_ARG);

    sc_strum_config_t bad = cfg;
    bad.iir_shift = 7;
    CHECK(sc_strum_config_validate(&bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.hysteresis = (uint16_t)(cfg.dead_zone + 1);
    CHECK(sc_strum_config_validate(&bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.vel_min = 0;
    CHECK(sc_strum_config_validate(&bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.vel_max = 128;
    CHECK(sc_strum_config_validate(&bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.vel_min = 100;
    bad.vel_max = 50;
    CHECK(sc_strum_config_validate(&bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.speed_max = bad.speed_min;
    CHECK(sc_strum_config_validate(&bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.center = 5000;
    CHECK(sc_strum_config_validate(&bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.center = 200; /* the "up" side has no room for six zones */
    CHECK(sc_strum_config_validate(&bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.dead_zone = 2000; /* leaves too little room: 6 zones of 7 codes, hysteresis 10 does not fit */
    bad.hysteresis = 10;
    CHECK(sc_strum_config_validate(&bad) == SC_ERR_INVALID_ARG);

    sc_strum_t st;
    CHECK(sc_strum_init(NULL, &cfg) == SC_ERR_INVALID_ARG);
    CHECK(sc_strum_init(&st, &bad) == SC_ERR_INVALID_ARG);
}

static void test_rest_and_dead_zone_noise(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048);
    for (int i = 0; i < 2000; i++) {
        /* Pseudo-noise that stays inside the dead zone (+-290). */
        const int noise = ((i * 37) % 581) - 290;
        feed(&r, (uint16_t)(2048 + noise), 1);
    }
    CHECK(r.count == 0);
}

static void test_down_stroke(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048);
    sweep(&r, 2048, 4095, 40, 1);
    CHECK(r.count == SC_STRUM_ZONES);
    for (size_t i = 0; i < r.count && i < SC_STRUM_ZONES; i++) {
        CHECK(r.events[i].string == i);
        CHECK(r.events[i].dir == SC_STRUM_DOWN);
        CHECK(r.events[i].velocity >= 1 && r.events[i].velocity <= 127);
    }
    /* Returning by the spring fires nothing. */
    const size_t before = r.count;
    sweep(&r, 4095, 2048, 40, 1);
    CHECK(r.count == before);
    /* The gesture is re-armed: a second stroke fires all six again. */
    sweep(&r, 2048, 4095, 40, 1);
    CHECK(r.count == 2 * SC_STRUM_ZONES);
    CHECK(r.events[SC_STRUM_ZONES].string == 0);
    CHECK(r.events[2 * SC_STRUM_ZONES - 1].string == 5);
}

static void test_up_stroke(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048);
    sweep(&r, 2048, 0, 40, 1);
    CHECK(r.count == SC_STRUM_ZONES);
    for (size_t i = 0; i < r.count && i < SC_STRUM_ZONES; i++) {
        CHECK(r.events[i].string == SC_STRUM_ZONES - 1 - i); /* treble to bass */
        CHECK(r.events[i].dir == SC_STRUM_UP);
    }
    const size_t before = r.count;
    sweep(&r, 0, 2048, 40, 1);
    CHECK(r.count == before);
}

static void test_boundary_thresholds(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048);
    /* Magnitude 359 is still dead; 360 fires string 0 (threshold D + H). */
    feed(&r, 2048 + 359, 1);
    CHECK(r.count == 0);
    feed(&r, 2048 + 360, 1);
    CHECK(r.count == 1 && r.events[0].string == 0);
    /* Zone 1 fires at 651, not before. */
    feed(&r, 2048 + 650, 1);
    CHECK(r.count == 1);
    feed(&r, 2048 + 651, 1);
    CHECK(r.count == 2 && r.events[1].string == 1);
}

static void test_hysteresis_under_oscillation(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048);
    sweep(&r, 2048, 2048 + 1000, 20, 1); /* commits zones 0..2 (boundary B2 = 300 + 2*291 = 882) */
    CHECK(r.count == 3);
    const size_t before = r.count;
    /* Oscillate around boundary B2 with an amplitude below the hysteresis. */
    for (int i = 0; i < 1000; i++) {
        const int mag = 882 + ((i & 1) ? 55 : -55);
        feed(&r, (uint16_t)(2048 + mag), 1);
    }
    CHECK(r.count == before);
    /* The same oscillation around the NEXT boundary must not fire either. */
    sweep(&r, 2048 + 882, 2048 + 1173 + 0, 20, 1);
    CHECK(r.count == before);
    for (int i = 0; i < 1000; i++) {
        const int mag = 1173 + ((i & 1) ? 55 : -55);
        feed(&r, (uint16_t)(2048 + mag), 1);
    }
    CHECK(r.count == before);
}

static void test_single_sample_jump(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048);
    const size_t n = feed(&r, 4095, 1);
    CHECK(n == SC_STRUM_ZONES);
    for (size_t i = 0; i < n; i++) {
        CHECK(r.events[i].string == i);
        CHECK(r.events[i].velocity == cfg.vel_max); /* 2047 codes/ms saturates */
    }
}

static void test_side_flip_in_one_sample(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048);
    sweep(&r, 2048, 2048 + 1300, 50, 1); /* zones 0..3 down */
    CHECK(r.count == 4);
    const size_t n = feed(&r, 0, 1); /* jump to the far "up" side */
    CHECK(n == SC_STRUM_ZONES);
    CHECK(r.events[4].dir == SC_STRUM_UP);
    CHECK(r.events[4].string == 5);
    CHECK(r.events[9].string == 0);
}

static void test_dead_zone_rearms_partial_stroke(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048);
    sweep(&r, 2048, 2048 + 1000, 20, 1);
    CHECK(r.count == 3);
    sweep(&r, 2048 + 1000, 2048, 20, 1);
    CHECK(r.count == 3);
    sweep(&r, 2048, 2048 + 500, 20, 1);
    CHECK(r.count == 4);
    CHECK(r.events[3].string == 0); /* started again from the lowest string */
}

static void test_velocity_mapping(void)
{
    sc_strum_config_t cfg = sc_strum_default_config();
    cfg.vel_min = 1;
    cfg.vel_max = 127;
    cfg.speed_min = 2.0f;
    cfg.speed_max = 10.0f;
    CHECK(sc_strum_velocity(&cfg, 0.0f) == 1);
    CHECK(sc_strum_velocity(&cfg, 2.0f) == 1);
    CHECK(sc_strum_velocity(&cfg, -5.0f) == 1);
    CHECK(sc_strum_velocity(&cfg, 10.0f) == 127);
    CHECK(sc_strum_velocity(&cfg, 1e9f) == 127);
    CHECK(sc_strum_velocity(&cfg, 6.0f) == 64);
    uint8_t prev = 0;
    for (int i = 0; i <= 120; i++) {
        const uint8_t v = sc_strum_velocity(&cfg, 0.1f * (float)i);
        CHECK(v >= 1 && v <= 127);
        CHECK(v >= prev); /* monotonic */
        prev = v;
    }
    cfg.vel_min = 40;
    cfg.vel_max = 90;
    CHECK(sc_strum_velocity(&cfg, 0.0f) == 40);
    CHECK(sc_strum_velocity(&cfg, 100.0f) == 90);
    CHECK(sc_strum_velocity(NULL, 5.0f) == 1);
}

static void test_fast_stroke_louder_than_slow(void)
{
    sc_strum_config_t cfg = test_config();
    cfg.speed_min = 1.0f;
    cfg.speed_max = 40.0f;
    cfg.vel_min = 10;
    cfg.vel_max = 120;

    rig_t slow;
    rig_init(&slow, &cfg, 2048);
    sweep(&slow, 2048, 4095, 3, 1); /* 3 codes/ms */
    rig_t fast;
    rig_init(&fast, &cfg, 2048);
    sweep(&fast, 2048, 4095, 35, 1); /* 35 codes/ms */

    CHECK(slow.count == SC_STRUM_ZONES && fast.count == SC_STRUM_ZONES);
    for (size_t i = 0; i < SC_STRUM_ZONES && i < slow.count && i < fast.count; i++) {
        CHECK(fast.events[i].velocity > slow.events[i].velocity);
    }
    CHECK(slow.events[0].velocity >= 10 && fast.events[5].velocity <= 120);
}

static void test_iir_filter_delays_but_keeps_zones(void)
{
    sc_strum_config_t cfg = sc_strum_default_config();
    cfg.iir_shift = 3;
    rig_t r;
    rig_init(&r, &cfg, 2048);
    /* A step far above the threshold: the filtered value converges gradually. */
    feed(&r, 3000, 1);
    CHECK(sc_strum_filtered(&r.st) > 2048 && sc_strum_filtered(&r.st) < 3000);
    for (int i = 0; i < 200; i++) {
        feed(&r, 3000, 1);
    }
    CHECK(sc_strum_filtered(&r.st) >= 2990 && sc_strum_filtered(&r.st) <= 3000);
    CHECK(r.count >= 1 && r.count <= SC_STRUM_ZONES);
    for (size_t i = 0; i < r.count; i++) {
        CHECK(r.events[i].string == i);
    }
    CHECK(sc_strum_filtered(NULL) == 0);
}

static void test_input_edge_cases(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048);
    sc_strum_event_t out[SC_STRUM_MAX_EVENTS];
    CHECK(sc_strum_update(NULL, 2048, 1, out) == 0);
    CHECK(sc_strum_update(&r.st, 2048, 1, NULL) == 0);
    /* Values above the ADC range are clamped, not wrapped. */
    CHECK(sc_strum_update(&r.st, 65535, 2000, out) == SC_STRUM_ZONES);
    CHECK(out[5].string == 5);
}

static void test_clock_wraparound(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048);
    r.now = UINT32_MAX - 5;
    sweep(&r, 2048, 4095, 40, 1); /* the clock wraps during the sweep */
    CHECK(r.count == SC_STRUM_ZONES);
    for (size_t i = 0; i < r.count; i++) {
        CHECK(r.events[i].velocity >= 1);
    }
}

static void test_startup_outside_dead_zone_is_silent(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 3800); /* powered up with the stick deflected */
    CHECK(r.count == 0);
    for (int i = 0; i < 50; i++) {
        feed(&r, 3800, 1);
    }
    CHECK(r.count == 0);
    sweep(&r, 3800, 2048, 50, 1);
    sweep(&r, 2048, 2048 + 500, 20, 1);
    CHECK(r.count == 1 && r.events[0].string == 0);
}

static void test_startup_inside_the_dead_zone_and_repeated_timestamp(void)
{
    const sc_strum_config_t cfg = test_config();
    rig_t r;
    rig_init(&r, &cfg, 2048 + 40); /* powered up slightly off the centre, still inside the dead zone */
    CHECK(r.count == 0);
    /* Two samples with the same timestamp: the elapsed time is treated as 1 ms, never 0. */
    sc_strum_event_t ev[SC_STRUM_MAX_EVENTS];
    CHECK(sc_strum_update(&r.st, 2048 + 41, 1000, ev) == 0);
    CHECK(sc_strum_update(&r.st, 2048 + 42, 1000, ev) == 0);
    sweep(&r, 2048 + 42, 2048 + 500, 20, 1);
    CHECK(r.count == 1 && r.events[0].string == 0);
}

int main(void)
{
    test_config_validation();
    test_rest_and_dead_zone_noise();
    test_down_stroke();
    test_up_stroke();
    test_boundary_thresholds();
    test_hysteresis_under_oscillation();
    test_single_sample_jump();
    test_side_flip_in_one_sample();
    test_dead_zone_rearms_partial_stroke();
    test_velocity_mapping();
    test_fast_stroke_louder_than_slow();
    test_iir_filter_delays_but_keeps_zones();
    test_input_edge_cases();
    test_clock_wraparound();
    test_startup_outside_dead_zone_is_silent();
    test_startup_inside_the_dead_zone_and_repeated_timestamp();

    TEST_FINISH();
}
