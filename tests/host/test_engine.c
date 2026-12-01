#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sc_engine.h"
#include "sc_midi.h"
#include "test_util.h"

/* A tiny "synthesizer" that tracks what a host would be sounding. Note Off for a
 * note that is not sounding is ignored (as a real synth does); the flag
 * orphan_offs counts them so tests can tell harmless from suspicious cases. */
typedef struct {
    int sounding[128];
    int cc7;
    int program;
    int all_notes_off_seen;
    int orphan_offs;
    int ons;
    int offs;
} host_t;

static void host_apply(host_t *h, const sc_midi_msg_t *m)
{
    switch (m->type) {
    case SC_MIDI_NOTE_ON:
        h->sounding[m->d1]++;
        h->ons++;
        break;
    case SC_MIDI_NOTE_OFF:
        h->offs++;
        if (h->sounding[m->d1] > 0) {
            h->sounding[m->d1]--;
        } else {
            h->orphan_offs++;
        }
        break;
    case SC_MIDI_CC:
        if (m->d1 == SC_MIDI_CC_VOLUME) {
            h->cc7 = m->d2;
        } else if (m->d1 == SC_MIDI_CC_ALL_NOTES_OFF) {
            h->all_notes_off_seen++;
            memset(h->sounding, 0, sizeof(h->sounding));
        }
        break;
    case SC_MIDI_PROGRAM: h->program = m->d1; break;
    }
}

static void host_apply_out(host_t *h, const sc_engine_out_t *out)
{
    for (size_t i = 0; i < out->count; i++) {
        host_apply(h, &out->msgs[i]);
    }
}

static int host_sounding_total(const host_t *h)
{
    int n = 0;
    for (int i = 0; i < 128; i++) {
        n += h->sounding[i];
    }
    return n;
}

static sc_engine_t make_engine(void)
{
    sc_engine_t e;
    sc_engine_config_t cfg = sc_engine_default_config();
    CHECK(sc_engine_init(&e, &cfg) == SC_OK);
    return e;
}

static int count_type(const sc_engine_out_t *out, sc_midi_type_t type)
{
    int n = 0;
    for (size_t i = 0; i < out->count; i++) {
        n += (out->msgs[i].type == type) ? 1 : 0;
    }
    return n;
}

static void test_init_validation(void)
{
    sc_engine_t e;
    sc_engine_config_t cfg = sc_engine_default_config();
    CHECK(sc_engine_init(&e, &cfg) == SC_OK);
    CHECK(e.mode == SC_MODE_STRUM && e.chord == -1 && e.volume == 100 && !e.link_up);
    CHECK(sc_engine_active_notes(&e) == 0);

    CHECK(sc_engine_init(NULL, &cfg) == SC_ERR_INVALID_ARG);
    CHECK(sc_engine_init(&e, NULL) == SC_ERR_INVALID_ARG);
    sc_engine_config_t bad = cfg;
    bad.channel = 16;
    CHECK(sc_engine_init(&e, &bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.volume_step = 0;
    CHECK(sc_engine_init(&e, &bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.volume_init = 128;
    CHECK(sc_engine_init(&e, &bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.program = 128;
    CHECK(sc_engine_init(&e, &bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.button_velocity = 0;
    CHECK(sc_engine_init(&e, &bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.note_timeout_ms = 0;
    CHECK(sc_engine_init(&e, &bad) == SC_ERR_INVALID_ARG);
    bad = cfg;
    bad.strum_sustain_ms = 0;
    CHECK(sc_engine_init(&e, &bad) == SC_ERR_INVALID_ARG);
}

static void test_button_mode_plays_whole_chord(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    sc_engine_mode_toggle(&e, &out);
    CHECK(e.mode == SC_MODE_BUTTON);

    CHECK(sc_engine_key(&e, SC_CHORD_C, true, 0, &out) == 6);
    static const uint8_t expected[6] = {60, 64, 67, 72, 76, 79};
    for (size_t i = 0; i < out.count && i < 6; i++) {
        CHECK(out.msgs[i].type == SC_MIDI_NOTE_ON);
        CHECK(out.msgs[i].d1 == expected[i]);
        CHECK(out.msgs[i].d2 == 100);
    }
    CHECK(sc_engine_active_notes(&e) == 6);

    CHECK(sc_engine_key(&e, SC_CHORD_C, false, 50, &out) == 6);
    CHECK(count_type(&out, SC_MIDI_NOTE_OFF) == 6);
    CHECK(sc_engine_active_notes(&e) == 0);
}

static void test_button_mode_chord_change_while_held(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    host_t h;
    memset(&h, 0, sizeof(h));
    sc_engine_mode_toggle(&e, &out);

    sc_engine_key(&e, SC_CHORD_C, true, 0, &out);
    host_apply_out(&h, &out);
    CHECK(sc_engine_key(&e, SC_CHORD_D, true, 10, &out) == 12);
    CHECK(count_type(&out, SC_MIDI_NOTE_OFF) == 6 && count_type(&out, SC_MIDI_NOTE_ON) == 6);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 6);
    CHECK(h.sounding[62] == 1 && h.sounding[60] == 0);

    /* Releasing the first key must not silence the chord that is now sounding. */
    CHECK(sc_engine_key(&e, SC_CHORD_C, false, 20, &out) == 0);
    CHECK(sc_engine_active_notes(&e) == 6);
    CHECK(sc_engine_key(&e, SC_CHORD_D, false, 30, &out) == 6);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 0 && h.orphan_offs == 0);
}

static void test_strum_mode_basic(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;

    /* Nothing sounds without a selected chord. */
    CHECK(sc_engine_strum(&e, 0, 100, 0, &out) == 0);
    CHECK(sc_engine_key(&e, SC_CHORD_C, true, 0, &out) == 0); /* selecting is silent */
    CHECK(e.chord == SC_CHORD_C);

    CHECK(sc_engine_strum(&e, 2, 90, 100, &out) == 1);
    CHECK(out.msgs[0].type == SC_MIDI_NOTE_ON && out.msgs[0].d1 == 67 && out.msgs[0].d2 == 90);

    /* Re-striking the same string ends the old note first. */
    CHECK(sc_engine_strum(&e, 2, 91, 200, &out) == 2);
    CHECK(out.msgs[0].type == SC_MIDI_NOTE_OFF && out.msgs[0].d1 == 67);
    CHECK(out.msgs[1].type == SC_MIDI_NOTE_ON && out.msgs[1].d1 == 67 && out.msgs[1].d2 == 91);
    CHECK(sc_engine_active_notes(&e) == 1);

    /* Invalid string and out-of-range velocity. */
    CHECK(sc_engine_strum(&e, 6, 100, 300, &out) == 0);
    CHECK(sc_engine_strum(&e, 255, 100, 300, &out) == 0);
    CHECK(sc_engine_strum(&e, 0, 0, 300, &out) == 1 && out.msgs[0].d2 == 1);
    CHECK(sc_engine_strum(&e, 1, 255, 300, &out) == 1 && out.msgs[0].d2 == 127);

    /* Releasing the key keeps the chord selected. */
    CHECK(sc_engine_key(&e, SC_CHORD_C, false, 400, &out) == 0);
    CHECK(e.chord == SC_CHORD_C);
    CHECK(sc_engine_strum(&e, 3, 100, 410, &out) == 1 && out.msgs[0].d1 == 72);
}

static void test_strum_chord_change_silences_old_notes(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    host_t h;
    memset(&h, 0, sizeof(h));

    sc_engine_key(&e, SC_CHORD_C, true, 0, &out);
    for (uint8_t s = 0; s < 6; s++) {
        sc_engine_strum(&e, s, 100, 10u + s, &out);
        host_apply_out(&h, &out);
    }
    CHECK(host_sounding_total(&h) == 6);
    CHECK(sc_engine_key(&e, SC_CHORD_G, true, 50, &out) == 6);
    CHECK(count_type(&out, SC_MIDI_NOTE_OFF) == 6);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 0 && h.orphan_offs == 0);
    /* Pressing the already selected chord again changes nothing. */
    CHECK(sc_engine_key(&e, SC_CHORD_G, true, 60, &out) == 0);
}

static void test_mode_toggle_with_active_notes(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    host_t h;
    memset(&h, 0, sizeof(h));

    sc_engine_key(&e, SC_CHORD_E, true, 0, &out);
    sc_engine_strum(&e, 0, 100, 1, &out);
    host_apply_out(&h, &out);
    sc_engine_strum(&e, 4, 100, 2, &out);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 2);

    CHECK(sc_engine_mode_toggle(&e, &out) == 2);
    CHECK(count_type(&out, SC_MIDI_NOTE_OFF) == 2);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 0);
    CHECK(e.mode == SC_MODE_BUTTON && e.chord == -1 && sc_engine_active_notes(&e) == 0);

    /* Back to STRUM with a BUTTON chord sounding. */
    sc_engine_key(&e, SC_CHORD_A, true, 10, &out);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 6);
    CHECK(sc_engine_mode_toggle(&e, &out) == 6);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 0 && h.orphan_offs == 0);
    CHECK(e.mode == SC_MODE_STRUM);
    /* The strum needs a fresh chord selection after a mode change. */
    CHECK(sc_engine_strum(&e, 0, 100, 20, &out) == 0);
}

static void test_volume_limits_and_steps(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;

    CHECK(sc_engine_volume(&e, +1, &out) == 1);
    CHECK(out.msgs[0].type == SC_MIDI_CC && out.msgs[0].d1 == 7 && out.msgs[0].d2 == 108);
    CHECK(sc_engine_volume(&e, -1, &out) == 1 && out.msgs[0].d2 == 100);
    CHECK(sc_engine_volume(&e, 0, &out) == 0);

    /* Saturate at the top: 100 -> 108 -> 116 -> 124 -> 127, then silent. */
    int last = 100;
    for (int i = 0; i < 20; i++) {
        if (sc_engine_volume(&e, +1, &out) == 1) {
            CHECK(out.msgs[0].d2 > last && out.msgs[0].d2 <= 127);
            last = out.msgs[0].d2;
        } else {
            CHECK(e.volume == 127);
        }
    }
    CHECK(e.volume == 127 && last == 127);
    CHECK(sc_engine_volume(&e, +1, &out) == 0); /* no overflow, no redundant CC */

    /* And at the bottom: no underflow. */
    for (int i = 0; i < 40; i++) {
        sc_engine_volume(&e, -1, &out);
        CHECK(e.volume <= 127);
    }
    CHECK(e.volume == 0);
    CHECK(sc_engine_volume(&e, -1, &out) == 0);
    CHECK(sc_engine_volume(&e, +1, &out) == 1 && out.msgs[0].d2 == 8);
}

static void test_volume_extreme_steps(void)
{
    sc_engine_t e;
    sc_engine_out_t out;
    sc_engine_config_t cfg = sc_engine_default_config();
    cfg.volume_step = 127;
    cfg.volume_init = 0;
    CHECK(sc_engine_init(&e, &cfg) == SC_OK);
    CHECK(sc_engine_volume(&e, -1, &out) == 0);
    CHECK(sc_engine_volume(&e, +1, &out) == 1 && out.msgs[0].d2 == 127);
    CHECK(sc_engine_volume(&e, +1, &out) == 0);
    CHECK(sc_engine_volume(&e, -1, &out) == 1 && out.msgs[0].d2 == 0);

    cfg.volume_step = 1;
    cfg.volume_init = 127;
    CHECK(sc_engine_init(&e, &cfg) == SC_OK);
    CHECK(sc_engine_volume(&e, -1, &out) == 1 && out.msgs[0].d2 == 126);
    CHECK(sc_engine_volume(&e, +1, &out) == 1 && out.msgs[0].d2 == 127);
}

static void test_timeouts(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    host_t h;
    memset(&h, 0, sizeof(h));

    /* Strum sustain: 800 ms by default. */
    sc_engine_key(&e, SC_CHORD_C, true, 1000, &out);
    sc_engine_strum(&e, 0, 100, 1000, &out);
    host_apply_out(&h, &out);
    CHECK(sc_engine_tick(&e, 1799, &out) == 0);
    CHECK(sc_engine_tick(&e, 1800, &out) == 1 && out.msgs[0].type == SC_MIDI_NOTE_OFF);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 0 && sc_engine_active_notes(&e) == 0);
    CHECK(sc_engine_tick(&e, 5000, &out) == 0); /* nothing left to end */

    /* BUTTON hold: the safety timeout ends a stuck key after 10 s. */
    sc_engine_mode_toggle(&e, &out);
    sc_engine_key(&e, SC_CHORD_F, true, 2000, &out);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 6);
    CHECK(sc_engine_tick(&e, 11999, &out) == 0);
    CHECK(sc_engine_tick(&e, 12000, &out) == 6);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 0 && h.orphan_offs == 0);
}

static void test_timeout_clock_wraparound(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    const uint32_t t0 = UINT32_MAX - 100u;
    sc_engine_key(&e, SC_CHORD_C, true, t0, &out);
    sc_engine_strum(&e, 0, 100, t0, &out); /* deadline wraps past zero */
    CHECK(sc_engine_tick(&e, t0 + 50u, &out) == 0);
    CHECK(sc_engine_tick(&e, UINT32_MAX, &out) == 0);
    CHECK(sc_engine_tick(&e, 5u, &out) == 0);
    CHECK(sc_engine_tick(&e, t0 + 800u, &out) == 1);
}

static void test_link_down_and_reconnect(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    host_t h;
    memset(&h, 0, sizeof(h));

    CHECK(sc_engine_link(&e, true, &out) == 3);
    CHECK(out.msgs[0].type == SC_MIDI_CC && out.msgs[0].d1 == SC_MIDI_CC_ALL_NOTES_OFF);
    CHECK(out.msgs[1].type == SC_MIDI_PROGRAM && out.msgs[1].d1 == 0);
    CHECK(out.msgs[2].type == SC_MIDI_CC && out.msgs[2].d1 == SC_MIDI_CC_VOLUME && out.msgs[2].d2 == 100);
    CHECK(e.link_up);
    host_apply_out(&h, &out);
    CHECK(h.all_notes_off_seen == 1 && h.cc7 == 100);

    sc_engine_key(&e, SC_CHORD_B, true, 0, &out);
    sc_engine_strum(&e, 0, 100, 1, &out);
    host_apply_out(&h, &out);
    sc_engine_strum(&e, 5, 100, 2, &out);
    host_apply_out(&h, &out);
    sc_engine_volume(&e, -1, &out); /* volume 92 */
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 2);

    /* Link drops: everything is ended and the keys are released. */
    CHECK(sc_engine_link(&e, false, &out) == 2);
    CHECK(count_type(&out, SC_MIDI_NOTE_OFF) == 2);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 0);
    CHECK(!e.link_up && e.chord == -1 && sc_engine_active_notes(&e) == 0);
    CHECK(sc_engine_tick(&e, 100000, &out) == 0);

    /* Reconnect resynchronises the host with the retained volume. */
    CHECK(sc_engine_link(&e, true, &out) == 3);
    CHECK(out.msgs[2].d2 == 92);
    host_apply_out(&h, &out);
    CHECK(h.cc7 == 92 && h.all_notes_off_seen == 2);
    /* The old chord selection did not survive the outage. */
    CHECK(sc_engine_strum(&e, 0, 100, 10, &out) == 0);
}

static void test_link_flap_with_notes_in_both_modes(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    host_t h;
    memset(&h, 0, sizeof(h));
    sc_engine_mode_toggle(&e, &out);
    sc_engine_key(&e, SC_CHORD_G, true, 0, &out);
    host_apply_out(&h, &out);
    for (int i = 0; i < 50; i++) {
        sc_engine_link(&e, (i & 1) == 0, &out);
        host_apply_out(&h, &out);
        CHECK(sc_engine_active_notes(&e) == 0);
        CHECK(host_sounding_total(&h) == 0);
    }
    CHECK(h.orphan_offs == 0);
}

static void test_invalid_inputs(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    CHECK(sc_engine_key(&e, SC_CHORD_COUNT, true, 0, &out) == 0);
    CHECK(sc_engine_key(&e, (sc_chord_t)-1, true, 0, &out) == 0);
    CHECK(sc_engine_key(&e, (sc_chord_t)255, true, 0, &out) == 0);
    CHECK(sc_engine_key(NULL, SC_CHORD_C, true, 0, &out) == 0);
    CHECK(sc_engine_key(&e, SC_CHORD_C, true, 0, NULL) == 0);
    CHECK(sc_engine_mode_toggle(NULL, &out) == 0);
    CHECK(sc_engine_mode_toggle(&e, NULL) == 0);
    CHECK(sc_engine_volume(NULL, 1, &out) == 0);
    CHECK(sc_engine_volume(&e, 1, NULL) == 0);
    CHECK(sc_engine_strum(NULL, 0, 1, 0, &out) == 0);
    CHECK(sc_engine_strum(&e, 0, 1, 0, NULL) == 0);
    CHECK(sc_engine_tick(NULL, 0, &out) == 0);
    CHECK(sc_engine_tick(&e, 0, NULL) == 0);
    CHECK(sc_engine_link(NULL, true, &out) == 0);
    CHECK(sc_engine_link(&e, true, NULL) == 0);
    CHECK(sc_engine_active_notes(NULL) == 0);
}

/* xorshift32: deterministic pseudo-random events. */
static uint32_t rng_next(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static void random_event(sc_engine_t *e, uint32_t *rng, uint32_t now, sc_engine_out_t *out)
{
    const uint32_t r = rng_next(rng);
    switch (r % 12) {
    case 0:
    case 1: sc_engine_key(e, (sc_chord_t)((r >> 8) % SC_CHORD_COUNT), ((r >> 16) & 1) != 0, now, out); break;
    case 2: sc_engine_mode_toggle(e, out); break;
    case 3: sc_engine_volume(e, ((r >> 8) & 1) ? 1 : -1, out); break;
    case 4:
    case 5: sc_engine_strum(e, (uint8_t)((r >> 8) % 8), (uint8_t)(r >> 16), now, out); break;
    case 6: sc_engine_tick(e, now, out); break;
    case 8: sc_engine_joy_click(e, ((r >> 8) & 3u) == 0, out); break;
    case 9:
    case 10: sc_engine_direction(e, (sc_dir_t)((r >> 8) % SC_DIR_COUNT), now, out); break;
    default:
        /* Link changes are rare in practice (seconds apart), so most of these slots just tick. */
        if (((r >> 8) % 32) == 0) {
            sc_engine_link(e, ((r >> 16) % 4) != 0, out);
        } else {
            sc_engine_tick(e, now, out);
        }
        break;
    }
}

static void test_random_storm_leaves_no_stuck_notes(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    host_t h;
    memset(&h, 0, sizeof(h));
    uint32_t rng = 0x12345678u;
    uint32_t now = UINT32_MAX - 50000u; /* the clock wraps during the run */

    for (int i = 0; i < 300000; i++) {
        now += 1u + (rng_next(&rng) % 7u);
        random_event(&e, &rng, now, &out);
        CHECK(out.count <= SC_ENGINE_MAX_OUT);
        host_apply_out(&h, &out);
        /* The host never sounds more notes than the engine believes are active. */
        CHECK(host_sounding_total(&h) == (int)sc_engine_active_notes(&e));
    }
    /* No Note Off was ever emitted for a note that was not sounding. */
    CHECK(h.orphan_offs == 0);

    /* Whatever the state is, a link loss plus the passage of time ends everything. */
    sc_engine_link(&e, false, &out);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 0 && sc_engine_active_notes(&e) == 0);
    CHECK(h.ons == h.offs);
}

static void test_congested_transport_never_sticks_notes(void)
{
    /* Engine -> bounded queue -> slow consumer -> host. The consumer pops once
     * every few events, so the queue saturates and Note On messages get dropped. */
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    sc_txq_t q;
    host_t h;
    memset(&h, 0, sizeof(h));
    sc_txq_init(&q);
    uint32_t rng = 0xCAFEBABEu;
    uint32_t now = 1000;
    size_t max_depth = 0;
    sc_midi_msg_t m;

    for (int i = 0; i < 200000; i++) {
        now += 1u + (rng_next(&rng) % 5u);
        random_event(&e, &rng, now, &out);
        for (size_t k = 0; k < out.count; k++) {
            (void)sc_txq_push(&q, &out.msgs[k]);
        }
        if (sc_txq_count(&q) > max_depth) {
            max_depth = sc_txq_count(&q);
        }
        if ((i % 13) == 0) { /* slow consumer */
            if (sc_txq_pop(&q, &m)) {
                host_apply(&h, &m);
            }
        }
    }
    CHECK(q.cancelled > 0); /* the queue was busy enough to cancel notes that never sounded */
    CHECK(max_depth > 8);
    CHECK(q.overflow == 0); /* and no Note Off, CC or Program Change was ever lost */

    /* Stop producing, end any note the engine still holds, drain the queue. */
    sc_engine_link(&e, false, &out);
    for (size_t k = 0; k < out.count; k++) {
        (void)sc_txq_push(&q, &out.msgs[k]);
    }
    while (sc_txq_pop(&q, &m)) {
        host_apply(&h, &m);
    }
    CHECK(q.overflow == 0);
    CHECK(host_sounding_total(&h) == 0);
}

static void test_stalled_transport_keeps_every_off_and_stays_bounded(void)
{
    /* The consumer is dead for a long time (BLE stalled) and then recovers. */
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    sc_txq_t q;
    host_t h;
    memset(&h, 0, sizeof(h));
    sc_txq_init(&q);
    uint32_t rng = 0xBADC0DEu;
    uint32_t now = 5000;
    sc_midi_msg_t m;

    for (int i = 0; i < 100000; i++) {
        now += 1u + (rng_next(&rng) % 3u);
        random_event(&e, &rng, now, &out);
        for (size_t k = 0; k < out.count; k++) {
            (void)sc_txq_push(&q, &out.msgs[k]);
        }
        CHECK(sc_txq_count(&q) <= SC_TXQ_CAPACITY);
    }
    CHECK(q.cancelled > 0); /* with the consumer dead, Note Off messages cancel their pending Note On */
    CHECK(q.overflow == 0);

    sc_engine_link(&e, false, &out);
    for (size_t k = 0; k < out.count; k++) {
        (void)sc_txq_push(&q, &out.msgs[k]);
    }
    while (sc_txq_pop(&q, &m)) {
        host_apply(&h, &m);
    }
    CHECK(q.overflow == 0);
    CHECK(host_sounding_total(&h) == 0);
}

static const sc_midi_msg_t *find_note_on(const sc_engine_out_t *out, uint8_t note)
{
    for (size_t i = 0; i < out->count; i++) {
        if (out->msgs[i].type == SC_MIDI_NOTE_ON && out->msgs[i].d1 == note) {
            return &out->msgs[i];
        }
    }
    return NULL;
}

/* Every Note On of `out` is one of `notes` and every one of `notes` appears exactly once. */
static bool note_ons_are(const sc_engine_out_t *out, const uint8_t *notes, size_t n)
{
    if ((size_t)count_type(out, SC_MIDI_NOTE_ON) != n) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if (find_note_on(out, notes[i]) == NULL) {
            return false;
        }
    }
    return true;
}

static sc_engine_t make_engine_in(sc_mode_t mode)
{
    sc_engine_config_t cfg = sc_engine_default_config();
    cfg.initial_mode = mode;
    sc_engine_t e;
    CHECK(sc_engine_init(&e, &cfg) == SC_OK);
    return e;
}

static const uint8_t k_c_natural[SC_CHORD_STRING_COUNT] = {60, 64, 67, 72, 76, 79};
static const uint8_t k_c_minor[SC_CHORD_STRING_COUNT] = {60, 63, 67, 72, 75, 79};
static const uint8_t k_c_sharp[SC_CHORD_STRING_COUNT] = {61, 65, 68, 73, 77, 80};
static const uint8_t k_c_flat[SC_CHORD_STRING_COUNT] = {59, 63, 66, 71, 75, 78};

static void test_initial_mode_and_validation(void)
{
    sc_engine_t e = make_engine_in(SC_MODE_BUTTON);
    CHECK(e.mode == SC_MODE_BUTTON && e.dir == SC_DIR_CENTER && e.quality == SC_QUALITY_MAJOR && e.shift == 0);
    sc_engine_config_t cfg = sc_engine_default_config();
    CHECK(cfg.initial_mode == SC_MODE_STRUM);
    cfg.initial_mode = (sc_mode_t)3;
    CHECK(sc_engine_init(&e, &cfg) == SC_ERR_INVALID_ARG);
    cfg.initial_mode = (sc_mode_t)-1;
    CHECK(sc_engine_init(&e, &cfg) == SC_ERR_INVALID_ARG);
}

static void test_direction_picks_the_chord_variation(void)
{
    sc_engine_t e = make_engine_in(SC_MODE_BUTTON);
    sc_engine_out_t out;
    host_t h;
    memset(&h, 0, sizeof(h));

    /* Key pressed with the stick at rest: the natural chord. */
    sc_engine_key(&e, SC_CHORD_C, true, 0, &out);
    CHECK(note_ons_are(&out, k_c_natural, 6));
    host_apply_out(&h, &out);

    /* Pushing down while the key is held re-sounds the chord as minor: six Note Off then six On. */
    CHECK(sc_engine_direction(&e, SC_DIR_DOWN, 100, &out) == 12);
    CHECK(count_type(&out, SC_MIDI_NOTE_OFF) == 6 && note_ons_are(&out, k_c_minor, 6));
    host_apply_out(&h, &out);

    CHECK(sc_engine_direction(&e, SC_DIR_RIGHT, 200, &out) == 12); /* flat */
    CHECK(note_ons_are(&out, k_c_flat, 6));
    host_apply_out(&h, &out);

    CHECK(sc_engine_direction(&e, SC_DIR_LEFT, 300, &out) == 12); /* sharp */
    CHECK(note_ons_are(&out, k_c_sharp, 6));
    host_apply_out(&h, &out);

    CHECK(sc_engine_direction(&e, SC_DIR_UP, 400, &out) == 12); /* natural again */
    CHECK(note_ons_are(&out, k_c_natural, 6));
    host_apply_out(&h, &out);

    /* The centre keeps what is sounding: returning the stick to rest does not re-sound anything. */
    CHECK(sc_engine_direction(&e, SC_DIR_DOWN, 500, &out) == 12);
    host_apply_out(&h, &out);
    CHECK(sc_engine_direction(&e, SC_DIR_CENTER, 600, &out) == 0);
    CHECK(e.quality == SC_QUALITY_MINOR);
    /* The same direction twice changes nothing. */
    CHECK(sc_engine_direction(&e, SC_DIR_DOWN, 700, &out) == 0);

    /* Releasing the key ends every note and goes back to the natural variation. */
    CHECK(sc_engine_key(&e, SC_CHORD_C, false, 800, &out) == 6);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 0 && h.orphan_offs == 0);
    CHECK(e.quality == SC_QUALITY_MAJOR && e.shift == 0);
    /* The stick is still pushed down, so the next key press is minor at once ... */
    sc_engine_key(&e, SC_CHORD_C, true, 850, &out);
    CHECK(note_ons_are(&out, k_c_minor, 6));
    sc_engine_key(&e, SC_CHORD_C, false, 860, &out);
    /* ... and with the stick back at rest it is natural. */
    sc_engine_direction(&e, SC_DIR_CENTER, 870, &out);
    sc_engine_key(&e, SC_CHORD_C, true, 900, &out);
    CHECK(note_ons_are(&out, k_c_natural, 6));
}

static void test_stick_already_pushed_when_the_key_is_pressed(void)
{
    sc_engine_t e = make_engine_in(SC_MODE_BUTTON);
    sc_engine_out_t out;
    CHECK(sc_engine_direction(&e, SC_DIR_DOWN, 0, &out) == 0); /* no key yet: nothing sounds */
    sc_engine_key(&e, SC_CHORD_C, true, 10, &out);
    CHECK(note_ons_are(&out, k_c_minor, 6)); /* minor from the first instant */
    sc_engine_key(&e, SC_CHORD_C, false, 20, &out);

    sc_engine_direction(&e, SC_DIR_CENTER, 30, &out);
    sc_engine_key(&e, SC_CHORD_C, true, 40, &out);
    CHECK(note_ons_are(&out, k_c_natural, 6)); /* the stick at rest means natural */
}

static void test_note_mode_dry_note_and_accidentals(void)
{
    sc_engine_t e = make_engine_in(SC_MODE_NOTE);
    sc_engine_out_t out;
    host_t h;
    memset(&h, 0, sizeof(h));

    CHECK(sc_engine_key(&e, SC_CHORD_C, true, 0, &out) == 1);
    CHECK(out.msgs[0].type == SC_MIDI_NOTE_ON && out.msgs[0].d1 == 60 && out.msgs[0].d2 == e.cfg.button_velocity);
    host_apply_out(&h, &out);
    CHECK(sc_engine_active_notes(&e) == 1);

    /* Down (minor) does not change a single note; left / right move it by a semitone. */
    CHECK(sc_engine_direction(&e, SC_DIR_DOWN, 50, &out) == 0);
    CHECK(sc_engine_direction(&e, SC_DIR_LEFT, 100, &out) == 2);
    CHECK(out.msgs[0].type == SC_MIDI_NOTE_OFF && out.msgs[0].d1 == 60);
    CHECK(out.msgs[1].type == SC_MIDI_NOTE_ON && out.msgs[1].d1 == 61);
    host_apply_out(&h, &out);
    CHECK(sc_engine_direction(&e, SC_DIR_RIGHT, 150, &out) == 2);
    CHECK(out.msgs[0].d1 == 61 && out.msgs[1].d1 == 59);
    host_apply_out(&h, &out);

    /* The joystick Y strum does nothing here. */
    CHECK(sc_engine_strum(&e, 2, 100, 200, &out) == 0);

    /* A second key replaces the first; releasing the old one does not touch the new note. */
    CHECK(sc_engine_key(&e, SC_CHORD_G, true, 250, &out) == 2);
    host_apply_out(&h, &out);
    CHECK(sc_engine_key(&e, SC_CHORD_C, false, 300, &out) == 0);
    CHECK(sc_engine_key(&e, SC_CHORD_G, false, 350, &out) == 1);
    host_apply_out(&h, &out);
    CHECK(host_sounding_total(&h) == 0 && h.orphan_offs == 0);
}

static void test_strum_mode_uses_only_the_x_axis(void)
{
    sc_engine_t e = make_engine_in(SC_MODE_STRUM);
    sc_engine_out_t out;
    sc_engine_key(&e, SC_CHORD_C, true, 0, &out);
    CHECK(out.count == 0);

    sc_engine_strum(&e, 1, 100, 10, &out);
    CHECK(find_note_on(&out, 64) != NULL); /* natural */

    CHECK(sc_engine_direction(&e, SC_DIR_LEFT, 20, &out) == 0); /* changes nothing that already rings */
    sc_engine_strum(&e, 1, 100, 30, &out);
    CHECK(find_note_on(&out, 65) != NULL); /* sharp */

    sc_engine_direction(&e, SC_DIR_RIGHT, 40, &out);
    sc_engine_strum(&e, 0, 100, 50, &out);
    CHECK(find_note_on(&out, 59) != NULL); /* flat */

    /* Up, down and the centre mean natural here: the Y axis is the strum, not a selector. */
    sc_engine_direction(&e, SC_DIR_DOWN, 60, &out);
    sc_engine_strum(&e, 0, 100, 70, &out);
    CHECK(find_note_on(&out, 60) != NULL);
    sc_engine_direction(&e, SC_DIR_UP, 80, &out);
    CHECK(e.quality == SC_QUALITY_MAJOR && e.shift == 0);

    /* Invalid directions are ignored. */
    CHECK(sc_engine_direction(&e, SC_DIR_COUNT, 90, &out) == 0);
    CHECK(sc_engine_direction(NULL, SC_DIR_LEFT, 90, &out) == 0);
    CHECK(sc_engine_direction(&e, SC_DIR_LEFT, 90, NULL) == 0);
}

static void test_joy_click_modes_and_positions(void)
{
    sc_engine_t e = make_engine_in(SC_MODE_BUTTON);
    sc_engine_out_t out;
    host_t h;
    memset(&h, 0, sizeof(h));

    CHECK(sc_engine_mode_position(&e) == 0);
    /* Something rings before each change; every change silences it. */
    sc_engine_key(&e, SC_CHORD_C, true, 0, &out);
    host_apply_out(&h, &out);
    sc_engine_joy_click(&e, false, &out); /* short: BUTTON -> NOTE */
    host_apply_out(&h, &out);
    CHECK(e.mode == SC_MODE_NOTE && sc_engine_mode_position(&e) == 1);
    CHECK(sc_engine_active_notes(&e) == 0 && host_sounding_total(&h) == 0 && e.chord == -1);

    sc_engine_key(&e, SC_CHORD_C, true, 10, &out);
    host_apply_out(&h, &out);
    sc_engine_joy_click(&e, false, &out); /* short: NOTE -> BUTTON */
    host_apply_out(&h, &out);
    CHECK(e.mode == SC_MODE_BUTTON && host_sounding_total(&h) == 0);

    sc_engine_joy_click(&e, true, &out); /* long: BUTTON -> STRUM */
    CHECK(e.mode == SC_MODE_STRUM && sc_engine_mode_position(&e) == 2);
    sc_engine_joy_click(&e, false, &out); /* short from STRUM: to BUTTON */
    CHECK(e.mode == SC_MODE_BUTTON);
    sc_engine_joy_click(&e, false, &out); /* NOTE */
    sc_engine_joy_click(&e, true, &out);  /* long from NOTE: STRUM */
    CHECK(e.mode == SC_MODE_STRUM);
    sc_engine_joy_click(&e, true, &out); /* long from STRUM: BUTTON */
    CHECK(e.mode == SC_MODE_BUTTON);

    CHECK(h.orphan_offs == 0 && h.ons == h.offs);
    CHECK(sc_engine_joy_click(NULL, false, &out) == 0 && sc_engine_joy_click(&e, false, NULL) == 0);
}

static void test_mode_position_of_a_null_engine(void)
{
    CHECK(sc_engine_mode_position(NULL) == 0);
}

static void test_toggle_still_switches_strum_and_button(void)
{
    sc_engine_t e = make_engine();
    sc_engine_out_t out;
    sc_engine_mode_toggle(&e, &out);
    CHECK(e.mode == SC_MODE_BUTTON);
    sc_engine_mode_toggle(&e, &out);
    CHECK(e.mode == SC_MODE_STRUM);
    sc_engine_joy_click(&e, false, &out);
    sc_engine_joy_click(&e, false, &out); /* NOTE */
    sc_engine_mode_toggle(&e, &out);      /* anything but STRUM goes to STRUM */
    CHECK(e.mode == SC_MODE_STRUM);
}

static void test_variation_is_natural_after_a_mode_change(void)
{
    sc_engine_t e = make_engine_in(SC_MODE_BUTTON);
    sc_engine_out_t out;
    sc_engine_key(&e, SC_CHORD_C, true, 0, &out);
    sc_engine_direction(&e, SC_DIR_DOWN, 10, &out); /* minor, key held */
    sc_engine_joy_click(&e, true, &out);            /* to STRUM: all off, the stick (down) means natural */
    CHECK(e.mode == SC_MODE_STRUM && e.quality == SC_QUALITY_MAJOR && e.shift == 0);
    sc_engine_direction(&e, SC_DIR_LEFT, 20, &out);
    sc_engine_joy_click(&e, true, &out); /* back to BUTTON: natural whatever the stick does */
    CHECK(e.mode == SC_MODE_BUTTON && e.quality == SC_QUALITY_MAJOR && e.shift == 0);
}

static void test_volume_min_max_limits(void)
{
    sc_engine_config_t cfg = sc_engine_default_config();
    CHECK(cfg.volume_min == 0 && cfg.volume_max == 127); /* the default range is unchanged */

    cfg.volume_min = 20;
    cfg.volume_max = 112;
    cfg.volume_init = 100;
    sc_engine_t e;
    sc_engine_out_t out;
    CHECK(sc_engine_init(&e, &cfg) == SC_OK);

    /* Up: 100 -> 108 -> 112 (the last step is cut to the limit), then nothing more. */
    CHECK(sc_engine_volume(&e, +1, &out) == 1 && out.msgs[0].d2 == 108);
    CHECK(sc_engine_volume(&e, +1, &out) == 1 && out.msgs[0].d2 == 112);
    CHECK(e.volume == 112);
    CHECK(sc_engine_volume(&e, +1, &out) == 0); /* at the limit: no message, so the caller can beep */
    CHECK(e.volume == 112);

    /* Down to the minimum: 112 -> 104 -> ... -> 24 -> 20, then nothing more. */
    int last = 112;
    int steps = 0;
    while (sc_engine_volume(&e, -1, &out) == 1) {
        CHECK(out.msgs[0].d2 < last && out.msgs[0].d2 >= 20);
        last = out.msgs[0].d2;
        CHECK(++steps < 100);
    }
    CHECK(last == 20 && e.volume == 20);
    CHECK(sc_engine_volume(&e, -1, &out) == 0);
    CHECK(sc_engine_volume(&e, +1, &out) == 1 && out.msgs[0].d2 == 28);

    /* The value sent on link up is inside the range too. */
    CHECK(sc_engine_link(&e, true, &out) == 3 && out.msgs[2].d2 == 28);
}

static void test_volume_limits_validation_and_init_clamp(void)
{
    sc_engine_t e;
    sc_engine_config_t cfg = sc_engine_default_config();
    cfg.volume_min = 50;
    cfg.volume_max = 40; /* min above max */
    CHECK(sc_engine_init(&e, &cfg) == SC_ERR_INVALID_ARG);
    cfg = sc_engine_default_config();
    cfg.volume_max = 128;
    CHECK(sc_engine_init(&e, &cfg) == SC_ERR_INVALID_ARG);

    /* A start-up volume outside the range is brought inside it. */
    cfg = sc_engine_default_config();
    cfg.volume_min = 10;
    cfg.volume_max = 90;
    cfg.volume_init = 100;
    CHECK(sc_engine_init(&e, &cfg) == SC_OK && e.volume == 90);
    cfg.volume_init = 0;
    CHECK(sc_engine_init(&e, &cfg) == SC_OK && e.volume == 10);
}

int main(void)
{
    sc_engine_t triad;
    sc_engine_config_t cfg = sc_engine_default_config();
    sc_engine_out_t out;
    cfg.triad_voicing = true;
    cfg.initial_mode = SC_MODE_BUTTON;
    CHECK(sc_engine_init(&triad, &cfg) == SC_OK);
    CHECK(sc_engine_key(&triad, SC_CHORD_C, true, 0, &out) == 3);
    CHECK(out.msgs[0].d1 == 60 && out.msgs[1].d1 == 64 && out.msgs[2].d1 == 67);
    CHECK(sc_engine_direction(&triad, SC_DIR_DOWN, 1, &out) == 6);
    CHECK(out.msgs[4].d1 == 63);
    CHECK(sc_engine_key(&triad, SC_CHORD_C, false, 2, &out) == 3);
    sc_engine_joy_click(&triad, true, &out);
    sc_engine_key(&triad, SC_CHORD_C, true, 3, &out);
    for (uint8_t i = 0; i < 6; ++i) {
        sc_engine_strum(&triad, i, 100, 4, &out);
        CHECK(out.msgs[out.count - 1].d1 == ((uint8_t[]){60, 64, 67})[i % 3]);
    }
    CHECK(sc_engine_active_notes(&triad) == 3);
    test_init_validation();
    test_button_mode_plays_whole_chord();
    test_button_mode_chord_change_while_held();
    test_strum_mode_basic();
    test_strum_chord_change_silences_old_notes();
    test_mode_toggle_with_active_notes();
    test_volume_limits_and_steps();
    test_volume_extreme_steps();
    test_timeouts();
    test_timeout_clock_wraparound();
    test_link_down_and_reconnect();
    test_link_flap_with_notes_in_both_modes();
    test_invalid_inputs();
    test_initial_mode_and_validation();
    test_direction_picks_the_chord_variation();
    test_stick_already_pushed_when_the_key_is_pressed();
    test_note_mode_dry_note_and_accidentals();
    test_strum_mode_uses_only_the_x_axis();
    test_joy_click_modes_and_positions();
    test_mode_position_of_a_null_engine();
    test_toggle_still_switches_strum_and_button();
    test_variation_is_natural_after_a_mode_change();
    test_volume_min_max_limits();
    test_volume_limits_validation_and_init_clamp();
    test_random_storm_leaves_no_stuck_notes();
    test_congested_transport_never_sticks_notes();
    test_stalled_transport_keeps_every_off_and_stays_bounded();

    TEST_FINISH();
}
