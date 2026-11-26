#include "sc_midi.h"

#include <string.h>

sc_midi_msg_t sc_midi_note_on(uint8_t channel, uint8_t note, uint8_t velocity)
{
    const sc_midi_msg_t m = {SC_MIDI_NOTE_ON, channel, note, velocity};
    return m;
}

sc_midi_msg_t sc_midi_note_off(uint8_t channel, uint8_t note)
{
    const sc_midi_msg_t m = {SC_MIDI_NOTE_OFF, channel, note, 0};
    return m;
}

sc_midi_msg_t sc_midi_cc(uint8_t channel, uint8_t controller, uint8_t value)
{
    const sc_midi_msg_t m = {SC_MIDI_CC, channel, controller, value};
    return m;
}

sc_midi_msg_t sc_midi_program(uint8_t channel, uint8_t program)
{
    const sc_midi_msg_t m = {SC_MIDI_PROGRAM, channel, program, 0};
    return m;
}

bool sc_midi_is_droppable(const sc_midi_msg_t *msg)
{
    return msg != NULL && msg->type == SC_MIDI_NOTE_ON;
}

size_t sc_midi_encode(const sc_midi_msg_t *msg, uint8_t out[3])
{
    if (msg == NULL || out == NULL || msg->channel > 15 || msg->d1 > 127 || msg->d2 > 127) {
        return 0;
    }
    switch (msg->type) {
    case SC_MIDI_NOTE_OFF:
        out[0] = (uint8_t)(0x80 | msg->channel);
        break;
    case SC_MIDI_NOTE_ON:
        out[0] = (uint8_t)(0x90 | msg->channel);
        break;
    case SC_MIDI_CC:
        out[0] = (uint8_t)(0xB0 | msg->channel);
        break;
    case SC_MIDI_PROGRAM:
        out[0] = (uint8_t)(0xC0 | msg->channel);
        out[1] = msg->d1;
        return 2;
    default:
        return 0;
    }
    out[1] = msg->d1;
    out[2] = msg->d2;
    return 3;
}

void sc_txq_init(sc_txq_t *q)
{
    if (q == NULL) {
        return;
    }
    q->head = 0;
    q->count = 0;
    q->dropped = 0;
    q->overflow = 0;
    q->cancelled = 0;
    memset(q->refused, 0, sizeof(q->refused));
}

/* Value-only messages: only the latest value matters, so a pending older one can be
 * overwritten or evicted without changing what the host ends up with. */
static bool is_replaceable(const sc_midi_msg_t *m)
{
    return m->type == SC_MIDI_PROGRAM || (m->type == SC_MIDI_CC && m->d1 == SC_MIDI_CC_VOLUME);
}

static sc_midi_msg_t *slot(sc_txq_t *q, size_t i)
{
    return &q->items[(q->head + i) % SC_TXQ_CAPACITY];
}

/* Overwrite a pending value-only message of the same kind. */
static bool coalesce(sc_txq_t *q, const sc_midi_msg_t *msg)
{
    if (msg->type == SC_MIDI_CC && msg->d1 == SC_MIDI_CC_ALL_NOTES_OFF) {
        /* A second All Notes Off is redundant unless a Note On was queued in between. */
        for (size_t i = q->count; i > 0; i--) {
            const sc_midi_msg_t *p = slot(q, i - 1);
            if (p->type == SC_MIDI_NOTE_ON) {
                return false;
            }
            if (p->type == SC_MIDI_CC && p->d1 == SC_MIDI_CC_ALL_NOTES_OFF && p->channel == msg->channel) {
                return true;
            }
        }
        return false;
    }
    if (!is_replaceable(msg)) {
        return false;
    }
    for (size_t i = q->count; i > 0; i--) {
        sc_midi_msg_t *p = slot(q, i - 1);
        const bool same = p->type == msg->type && p->channel == msg->channel &&
                          (msg->type == SC_MIDI_PROGRAM || p->d1 == msg->d1);
        if (same) {
            *p = *msg;
            return true;
        }
    }
    return false;
}

static bool note_in_range(const sc_midi_msg_t *m)
{
    return m->channel <= 15 && m->d1 <= 127;
}

static void refused_set(sc_txq_t *q, const sc_midi_msg_t *m, bool value)
{
    if (!note_in_range(m)) {
        return;
    }
    const uint8_t bit = (uint8_t)(1u << (m->d1 & 7));
    if (value) {
        q->refused[m->channel][m->d1 >> 3] |= bit;
    } else {
        q->refused[m->channel][m->d1 >> 3] &= (uint8_t)~bit;
    }
}

static bool refused_get(const sc_txq_t *q, const sc_midi_msg_t *m)
{
    return note_in_range(m) && (q->refused[m->channel][m->d1 >> 3] & (1u << (m->d1 & 7))) != 0;
}

/* Remove item i, keeping order. */
static void remove_at(sc_txq_t *q, size_t i)
{
    for (size_t j = i; j + 1 < q->count; j++) {
        *slot(q, j) = *slot(q, j + 1);
    }
    q->count--;
}

/* A Note Off whose Note On is still waiting in the queue (or was refused) cancels it:
 * the host would only see a note that starts and stops at once, or an orphan Off. */
static bool cancel_with_pending_on(sc_txq_t *q, const sc_midi_msg_t *off)
{
    if (refused_get(q, off)) {
        refused_set(q, off, false);
        q->cancelled++;
        return true;
    }
    for (size_t i = q->count; i > 0; i--) {
        const sc_midi_msg_t *p = slot(q, i - 1);
        if (p->type == SC_MIDI_NOTE_ON && p->channel == off->channel && p->d1 == off->d1) {
            remove_at(q, i - 1);
            q->cancelled++;
            return true;
        }
    }
    return false;
}

/* Remove the oldest pending Note On (want_note_on) or replaceable value-only message. */
static bool evict_oldest(sc_txq_t *q, bool want_note_on)
{
    for (size_t i = 0; i < q->count; i++) {
        const sc_midi_msg_t *p = slot(q, i);
        const bool match = want_note_on ? (p->type == SC_MIDI_NOTE_ON) : is_replaceable(p);
        if (!match) {
            continue;
        }
        if (want_note_on) {
            refused_set(q, p, true); /* its later Note Off must be absorbed too */
        }
        remove_at(q, i);
        return true;
    }
    return false;
}

sc_err_t sc_txq_push(sc_txq_t *q, const sc_midi_msg_t *msg)
{
    if (q == NULL || msg == NULL) {
        return SC_ERR_INVALID_ARG;
    }
    if (msg->type == SC_MIDI_NOTE_ON) {
        /* Refuse Note On while no more than the reserve is free. */
        if (SC_TXQ_CAPACITY - q->count <= SC_TXQ_RESERVE) {
            q->dropped++;
            refused_set(q, msg, true);
            return SC_ERR_FULL;
        }
        refused_set(q, msg, false);
    } else if (msg->type == SC_MIDI_NOTE_OFF && cancel_with_pending_on(q, msg)) {
        return SC_OK;
    } else if (coalesce(q, msg)) {
        return SC_OK;
    } else if (q->count >= SC_TXQ_CAPACITY) {
        /* Completely full. A pending Note On never sounded, so dropping it is harmless;
         * failing that, drop a stale value-only message. Only a queue full of Note Off
         * for sounding notes and All Notes Off loses a message. */
        if (evict_oldest(q, true) || evict_oldest(q, false)) {
            q->dropped++;
        } else {
            q->overflow++;
            return SC_ERR_FULL;
        }
    }
    *slot(q, q->count) = *msg;
    q->count++;
    return SC_OK;
}

bool sc_txq_pop(sc_txq_t *q, sc_midi_msg_t *out)
{
    if (q == NULL || out == NULL || q->count == 0) {
        return false;
    }
    *out = q->items[q->head];
    q->head = (q->head + 1) % SC_TXQ_CAPACITY;
    q->count--;
    return true;
}

size_t sc_txq_count(const sc_txq_t *q)
{
    return q == NULL ? 0 : q->count;
}
