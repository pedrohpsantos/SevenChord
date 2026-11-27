#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sc_midi.h"
#include "test_util.h"

static void test_constructors(void)
{
    const sc_midi_msg_t on = sc_midi_note_on(3, 60, 100);
    CHECK(on.type == SC_MIDI_NOTE_ON && on.channel == 3 && on.d1 == 60 && on.d2 == 100);
    const sc_midi_msg_t off = sc_midi_note_off(3, 60);
    CHECK(off.type == SC_MIDI_NOTE_OFF && off.d1 == 60 && off.d2 == 0);
    const sc_midi_msg_t cc = sc_midi_cc(0, SC_MIDI_CC_VOLUME, 127);
    CHECK(cc.type == SC_MIDI_CC && cc.d1 == 7 && cc.d2 == 127);
    const sc_midi_msg_t pc = sc_midi_program(15, 5);
    CHECK(pc.type == SC_MIDI_PROGRAM && pc.d1 == 5);
    CHECK(SC_MIDI_CC_ALL_NOTES_OFF == 123);
}

static void test_encode(void)
{
    uint8_t b[3] = {0};
    sc_midi_msg_t m = sc_midi_note_on(3, 60, 100);
    CHECK(sc_midi_encode(&m, b) == 3 && b[0] == 0x93 && b[1] == 0x3C && b[2] == 0x64);
    m = sc_midi_note_off(3, 60);
    CHECK(sc_midi_encode(&m, b) == 3 && b[0] == 0x83 && b[1] == 0x3C && b[2] == 0x00);
    m = sc_midi_cc(0, SC_MIDI_CC_VOLUME, 127);
    CHECK(sc_midi_encode(&m, b) == 3 && b[0] == 0xB0 && b[1] == 0x07 && b[2] == 0x7F);
    m = sc_midi_cc(9, SC_MIDI_CC_ALL_NOTES_OFF, 0);
    CHECK(sc_midi_encode(&m, b) == 3 && b[0] == 0xB9 && b[1] == 123 && b[2] == 0);
    m = sc_midi_program(15, 5);
    memset(b, 0xEE, sizeof(b));
    CHECK(sc_midi_encode(&m, b) == 2 && b[0] == 0xCF && b[1] == 0x05 && b[2] == 0xEE);

    /* Extremes are valid. */
    m = sc_midi_note_on(15, 127, 127);
    CHECK(sc_midi_encode(&m, b) == 3 && b[0] == 0x9F && b[1] == 127 && b[2] == 127);
}

static void test_encode_rejects_invalid(void)
{
    uint8_t b[3];
    sc_midi_msg_t m = sc_midi_note_on(16, 60, 100);
    CHECK(sc_midi_encode(&m, b) == 0);
    m = sc_midi_note_on(0, 128, 100);
    CHECK(sc_midi_encode(&m, b) == 0);
    m = sc_midi_note_on(0, 60, 128);
    CHECK(sc_midi_encode(&m, b) == 0);
    m = sc_midi_note_on(0, 60, 100);
    m.type = (sc_midi_type_t)99;
    CHECK(sc_midi_encode(&m, b) == 0);
    CHECK(sc_midi_encode(NULL, b) == 0);
    m = sc_midi_note_on(0, 60, 100);
    CHECK(sc_midi_encode(&m, NULL) == 0);
}

static void test_droppable_policy(void)
{
    sc_midi_msg_t m = sc_midi_note_on(0, 60, 100);
    CHECK(sc_midi_is_droppable(&m));
    m = sc_midi_note_off(0, 60);
    CHECK(!sc_midi_is_droppable(&m));
    m = sc_midi_cc(0, 7, 1);
    CHECK(!sc_midi_is_droppable(&m));
    m = sc_midi_cc(0, 123, 0);
    CHECK(!sc_midi_is_droppable(&m));
    m = sc_midi_program(0, 1);
    CHECK(!sc_midi_is_droppable(&m));
    CHECK(!sc_midi_is_droppable(NULL));
}

static void test_queue_fifo_and_wrap(void)
{
    sc_txq_t q;
    sc_txq_init(&q);
    sc_midi_msg_t out;
    CHECK(!sc_txq_pop(&q, &out));
    /* Many wrap-arounds with a small backlog keep strict FIFO order. */
    uint8_t next_push = 0, next_pop = 0;
    for (int i = 0; i < 5000; i++) {
        for (int k = 0; k < 3; k++) {
            const sc_midi_msg_t m = sc_midi_cc(0, 1, next_push);
            CHECK(sc_txq_push(&q, &m) == SC_OK);
            next_push = (uint8_t)((next_push + 1) & 127);
        }
        for (int k = 0; k < 3; k++) {
            CHECK(sc_txq_pop(&q, &out));
            CHECK(out.d2 == next_pop);
            next_pop = (uint8_t)((next_pop + 1) & 127);
        }
    }
    CHECK(sc_txq_count(&q) == 0);
    CHECK(q.dropped == 0 && q.overflow == 0);
}

static void test_queue_reserve_protects_note_off(void)
{
    sc_txq_t q;
    sc_txq_init(&q);
    size_t accepted = 0;
    for (int i = 0; i < SC_TXQ_CAPACITY; i++) {
        const sc_midi_msg_t on = sc_midi_note_on(0, (uint8_t)(i & 127), 100);
        if (sc_txq_push(&q, &on) == SC_OK) {
            accepted++;
        }
    }
    /* Note On stops being accepted once only the reserve is left. */
    CHECK(accepted == SC_TXQ_CAPACITY - SC_TXQ_RESERVE);
    CHECK(q.dropped == SC_TXQ_RESERVE);
    /* The whole reserve is still available to Note Off. */
    for (int i = 0; i < SC_TXQ_RESERVE; i++) {
        const sc_midi_msg_t off = sc_midi_note_off(0, (uint8_t)(100 + i)); /* no pending Note On with these notes */
        CHECK(sc_txq_push(&q, &off) == SC_OK);
    }
    CHECK(sc_txq_count(&q) == SC_TXQ_CAPACITY);
    CHECK(q.overflow == 0);
    /* Completely full: a Note Off evicts the oldest Note On instead of being lost. */
    const sc_midi_msg_t off = sc_midi_note_off(0, 120);
    CHECK(sc_txq_push(&q, &off) == SC_OK);
    CHECK(q.overflow == 0);
    CHECK(sc_txq_count(&q) == SC_TXQ_CAPACITY);
    /* The first Note On (note 0) is gone; the second is now the oldest. */
    sc_midi_msg_t first;
    CHECK(sc_txq_pop(&q, &first));
    CHECK(first.type == SC_MIDI_NOTE_ON && first.d1 == 1);
    /* A Note On is refused again while full. */
    const sc_midi_msg_t on = sc_midi_note_on(0, 5, 5);
    CHECK(sc_txq_push(&q, &on) == SC_ERR_FULL);
}

static void test_queue_loses_off_only_when_full_of_non_droppable(void)
{
    sc_txq_t q;
    sc_txq_init(&q);
    for (int i = 0; i < SC_TXQ_CAPACITY; i++) {
        const sc_midi_msg_t cc = sc_midi_cc(0, 1, (uint8_t)(i & 127)); /* controller 1: not replaceable */
        CHECK(sc_txq_push(&q, &cc) == SC_OK);
    }
    const sc_midi_msg_t off = sc_midi_note_off(0, 60);
    CHECK(sc_txq_push(&q, &off) == SC_ERR_FULL);
    CHECK(q.overflow == 1);
    CHECK(sc_txq_count(&q) == SC_TXQ_CAPACITY);
}

static void test_queue_coalesces_value_only_messages(void)
{
    sc_txq_t q;
    sc_txq_init(&q);
    sc_midi_msg_t m;
    for (int i = 0; i < 200; i++) {
        const sc_midi_msg_t vol = sc_midi_cc(0, SC_MIDI_CC_VOLUME, (uint8_t)(i % 128));
        CHECK(sc_txq_push(&q, &vol) == SC_OK);
    }
    CHECK(sc_txq_count(&q) == 1); /* a burst of volume changes keeps only the latest */
    CHECK(sc_txq_pop(&q, &m) && m.type == SC_MIDI_CC && m.d2 == 199 % 128);

    /* Different channels, controllers and Program Change are kept apart. */
    const sc_midi_msg_t a = sc_midi_cc(0, SC_MIDI_CC_VOLUME, 10);
    const sc_midi_msg_t b = sc_midi_cc(1, SC_MIDI_CC_VOLUME, 20);
    const sc_midi_msg_t c = sc_midi_cc(0, 1, 30);
    const sc_midi_msg_t d = sc_midi_program(0, 4);
    const sc_midi_msg_t d2 = sc_midi_program(0, 9);
    CHECK(sc_txq_push(&q, &a) == SC_OK && sc_txq_push(&q, &b) == SC_OK);
    CHECK(sc_txq_push(&q, &c) == SC_OK && sc_txq_push(&q, &d) == SC_OK);
    CHECK(sc_txq_push(&q, &d2) == SC_OK);
    CHECK(sc_txq_count(&q) == 4);
    /* Note Off messages are never merged: each one matters. */
    const sc_midi_msg_t off = sc_midi_note_off(0, 60);
    const sc_midi_msg_t panic = sc_midi_cc(0, SC_MIDI_CC_ALL_NOTES_OFF, 0);
    CHECK(sc_txq_push(&q, &off) == SC_OK && sc_txq_push(&q, &off) == SC_OK);
    CHECK(sc_txq_push(&q, &panic) == SC_OK && sc_txq_push(&q, &panic) == SC_OK);
    CHECK(sc_txq_count(&q) == 7); /* the repeated All Notes Off collapsed into one */
    const sc_midi_msg_t on = sc_midi_note_on(0, 50, 100);
    CHECK(sc_txq_push(&q, &on) == SC_OK && sc_txq_push(&q, &panic) == SC_OK);
    CHECK(sc_txq_count(&q) == 9); /* a Note On in between makes the second one meaningful */
}

static void test_queue_full_evicts_stale_volume_before_losing_off(void)
{
    sc_txq_t q;
    sc_txq_init(&q);
    /* Fill with messages that cannot be merged or evicted, except one volume value. */
    const sc_midi_msg_t vol = sc_midi_cc(0, SC_MIDI_CC_VOLUME, 50);
    CHECK(sc_txq_push(&q, &vol) == SC_OK);
    for (int i = 1; i < SC_TXQ_CAPACITY; i++) {
        const sc_midi_msg_t off = sc_midi_note_off(0, (uint8_t)(i & 127));
        CHECK(sc_txq_push(&q, &off) == SC_OK);
    }
    CHECK(sc_txq_count(&q) == SC_TXQ_CAPACITY);
    const sc_midi_msg_t last = sc_midi_note_off(0, 100);
    CHECK(sc_txq_push(&q, &last) == SC_OK); /* the stale volume made room */
    CHECK(q.overflow == 0 && q.dropped == 1);
    sc_midi_msg_t m;
    CHECK(sc_txq_pop(&q, &m) && m.type == SC_MIDI_NOTE_OFF && m.d1 == 1);
}

static void test_note_off_cancels_pending_note_on(void)
{
    sc_txq_t q;
    sc_txq_init(&q);
    const sc_midi_msg_t on1 = sc_midi_note_on(0, 60, 100);
    const sc_midi_msg_t on2 = sc_midi_note_on(0, 64, 100);
    const sc_midi_msg_t off1 = sc_midi_note_off(0, 60);
    CHECK(sc_txq_push(&q, &on1) == SC_OK && sc_txq_push(&q, &on2) == SC_OK);
    CHECK(sc_txq_push(&q, &off1) == SC_OK);
    CHECK(sc_txq_count(&q) == 1 && q.cancelled == 1); /* only the 64 note remains */
    sc_midi_msg_t m;
    CHECK(sc_txq_pop(&q, &m) && m.type == SC_MIDI_NOTE_ON && m.d1 == 64);

    /* A Note On that already left the queue is not cancelled: its Off must go out. */
    const sc_midi_msg_t off2 = sc_midi_note_off(0, 64);
    CHECK(sc_txq_push(&q, &off2) == SC_OK && sc_txq_count(&q) == 1);
    CHECK(sc_txq_pop(&q, &m) && m.type == SC_MIDI_NOTE_OFF && m.d1 == 64);

    /* Same note on another channel is unrelated. */
    const sc_midi_msg_t on_ch1 = sc_midi_note_on(1, 60, 100);
    const sc_midi_msg_t off_ch0 = sc_midi_note_off(0, 60);
    CHECK(sc_txq_push(&q, &on_ch1) == SC_OK && sc_txq_push(&q, &off_ch0) == SC_OK);
    CHECK(sc_txq_count(&q) == 2);

    /* Retrigger: Off, On, Off with the first On already sent -> host sees On, Off. */
    sc_txq_init(&q);
    const sc_midi_msg_t o = sc_midi_note_off(0, 70);
    const sc_midi_msg_t n = sc_midi_note_on(0, 70, 90);
    CHECK(sc_txq_push(&q, &o) == SC_OK && sc_txq_push(&q, &n) == SC_OK && sc_txq_push(&q, &o) == SC_OK);
    CHECK(sc_txq_count(&q) == 1);
    CHECK(sc_txq_pop(&q, &m) && m.type == SC_MIDI_NOTE_OFF);
}

static void test_refused_note_on_absorbs_its_off(void)
{
    sc_txq_t q;
    sc_txq_init(&q);
    for (int i = 0; i < SC_TXQ_CAPACITY - SC_TXQ_RESERVE; i++) {
        const sc_midi_msg_t on = sc_midi_note_on(0, (uint8_t)i, 100);
        CHECK(sc_txq_push(&q, &on) == SC_OK);
    }
    const sc_midi_msg_t refused = sc_midi_note_on(0, 100, 100);
    CHECK(sc_txq_push(&q, &refused) == SC_ERR_FULL);
    CHECK(q.dropped == 1);
    const size_t before = sc_txq_count(&q);
    const sc_midi_msg_t off = sc_midi_note_off(0, 100);
    CHECK(sc_txq_push(&q, &off) == SC_OK);
    CHECK(sc_txq_count(&q) == before && q.cancelled == 1); /* the host never heard note 100 */
    /* A second Off for the same note is a real one (the bit was consumed). */
    CHECK(sc_txq_push(&q, &off) == SC_OK && sc_txq_count(&q) == before + 1);

    /* An accepted Note On clears the refusal. */
    sc_midi_msg_t m;
    while (sc_txq_pop(&q, &m)) {
    }
    const sc_midi_msg_t again = sc_midi_note_on(0, 100, 100);
    CHECK(sc_txq_push(&q, &again) == SC_OK);
    CHECK(sc_txq_push(&q, &off) == SC_OK); /* cancels the pending On, not a stale refusal */
    CHECK(sc_txq_count(&q) == 0);
}

static void test_evicted_note_on_absorbs_its_off(void)
{
    sc_txq_t q;
    sc_txq_init(&q);
    for (int i = 0; i < SC_TXQ_CAPACITY - SC_TXQ_RESERVE; i++) {
        const sc_midi_msg_t on = sc_midi_note_on(0, (uint8_t)i, 100);
        CHECK(sc_txq_push(&q, &on) == SC_OK);
    }
    for (int i = 0; i < SC_TXQ_RESERVE; i++) {
        const sc_midi_msg_t off = sc_midi_note_off(0, (uint8_t)(100 + i));
        CHECK(sc_txq_push(&q, &off) == SC_OK);
    }
    const sc_midi_msg_t more = sc_midi_note_off(0, 120);
    CHECK(sc_txq_push(&q, &more) == SC_OK); /* evicts the Note On of note 0 */
    CHECK(q.overflow == 0 && q.dropped == 1);
    const size_t before = sc_txq_count(&q);
    const sc_midi_msg_t off0 = sc_midi_note_off(0, 0);
    CHECK(sc_txq_push(&q, &off0) == SC_OK);
    CHECK(sc_txq_count(&q) == before && q.cancelled == 1);
}

static void test_refusal_bitmap_ignores_out_of_range_messages(void)
{
    /* A saturated queue refuses Note On and records it in a bitmap indexed by channel and note.
     * Messages with an invalid channel or note must not write outside that bitmap (AddressSanitizer
     * aborts the test if they do). */
    sc_txq_t q;
    sc_txq_init(&q);
    for (int i = 0; i < SC_TXQ_CAPACITY; i++) {
        const sc_midi_msg_t on = sc_midi_note_on(0, (uint8_t)(i & 127), 100);
        (void)sc_txq_push(&q, &on);
    }
    sc_midi_msg_t bad_note = sc_midi_note_on(0, 5, 100);
    bad_note.d1 = 200;
    sc_midi_msg_t bad_channel = sc_midi_note_on(0, 5, 100);
    bad_channel.channel = 20;
    CHECK(sc_txq_push(&q, &bad_note) == SC_ERR_FULL);
    CHECK(sc_txq_push(&q, &bad_channel) == SC_ERR_FULL);
    CHECK(q.dropped >= 2);
}

static void test_queue_null_arguments(void)
{
    sc_txq_t q;
    sc_txq_init(&q);
    sc_midi_msg_t m = sc_midi_note_on(0, 1, 1);
    CHECK(sc_txq_push(NULL, &m) == SC_ERR_INVALID_ARG);
    CHECK(sc_txq_push(&q, NULL) == SC_ERR_INVALID_ARG);
    CHECK(!sc_txq_pop(NULL, &m));
    CHECK(!sc_txq_pop(&q, NULL));
    CHECK(sc_txq_count(NULL) == 0);
    sc_txq_init(NULL);
}

int main(void)
{
    test_constructors();
    test_encode();
    test_encode_rejects_invalid();
    test_droppable_policy();
    test_queue_fifo_and_wrap();
    test_queue_reserve_protects_note_off();
    test_queue_loses_off_only_when_full_of_non_droppable();
    test_queue_coalesces_value_only_messages();
    test_queue_full_evicts_stale_volume_before_losing_off();
    test_note_off_cancels_pending_note_on();
    test_refused_note_on_absorbs_its_off();
    test_evicted_note_on_absorbs_its_off();
    test_refusal_bitmap_ignores_out_of_range_messages();
    test_queue_null_arguments();

    TEST_FINISH();
}
