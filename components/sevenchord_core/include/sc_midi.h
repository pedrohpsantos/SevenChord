/*
 * MIDI messages used by the instrument and the bounded transmit queue that
 * carries them. Pure logic: no ESP-IDF, FreeRTOS or BLE dependency.
 *
 * Delivery policy (zero stuck notes): only Note On may be dropped under
 * congestion. Note Off, Control Change and Program Change are never dropped
 * while the queue has any room, and Note On is refused earlier so that room
 * is always left for them (SC_TXQ_RESERVE slots). If the queue is completely
 * full, the oldest pending Note On is evicted to make room for a non-droppable
 * message; only a queue full of non-droppable messages loses one (counted in
 * overflow, which must stay 0). The queue is a single FIFO so a Note Off can
 * never overtake the Note On it belongs to. A Note Off whose Note On is still
 * queued (or was refused) cancels it instead of being sent: the host never
 * heard the note, so nothing is left to stop.
 */
#ifndef SC_MIDI_H
#define SC_MIDI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sevenchord_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SC_MIDI_CC_VOLUME 7
#define SC_MIDI_CC_ALL_NOTES_OFF 123

typedef enum {
    SC_MIDI_NOTE_OFF = 0,
    SC_MIDI_NOTE_ON,
    SC_MIDI_CC,
    SC_MIDI_PROGRAM
} sc_midi_type_t;

typedef struct {
    sc_midi_type_t type;
    uint8_t channel; /**< 0..15. */
    uint8_t d1;      /**< Note, controller number or program (0..127). */
    uint8_t d2;      /**< Velocity or controller value (0..127); unused for Program Change. */
} sc_midi_msg_t;

sc_midi_msg_t sc_midi_note_on(uint8_t channel, uint8_t note, uint8_t velocity);
sc_midi_msg_t sc_midi_note_off(uint8_t channel, uint8_t note);
sc_midi_msg_t sc_midi_cc(uint8_t channel, uint8_t controller, uint8_t value);
sc_midi_msg_t sc_midi_program(uint8_t channel, uint8_t program);

/** True only for Note On: the one message type allowed to be dropped. */
bool sc_midi_is_droppable(const sc_midi_msg_t *msg);

/**
 * Encode a message as raw MIDI bytes.
 *
 * @param out  Receives 3 bytes (2 for Program Change).
 * @return Number of bytes written, or 0 if the message is invalid
 *         (NULL, channel > 15, data byte > 127, unknown type).
 */
size_t sc_midi_encode(const sc_midi_msg_t *msg, uint8_t out[3]);

#define SC_TXQ_CAPACITY 64
#define SC_TXQ_RESERVE 16 /**< Slots that only non-droppable messages may use. */

typedef struct {
    sc_midi_msg_t items[SC_TXQ_CAPACITY];
    size_t head;
    size_t count;
    uint32_t dropped;        /**< Note On messages that were refused or evicted (they never sound). */
    uint32_t cancelled;      /**< Note Off messages absorbed because their Note On never reached the host. */
    uint32_t overflow;       /**< Non-droppable messages that found the queue full (must stay 0). */
    uint8_t refused[16][16]; /**< Bitmap per channel of notes whose last Note On did not reach the host. */
} sc_txq_t;

void sc_txq_init(sc_txq_t *q);

/**
 * Append a message.
 *
 * @return SC_OK; SC_ERR_FULL if a Note On was dropped or a non-droppable
 *         message found the queue completely full; SC_ERR_INVALID_ARG on NULL.
 */
sc_err_t sc_txq_push(sc_txq_t *q, const sc_midi_msg_t *msg);

/** Remove the oldest message. Returns false when empty. */
bool sc_txq_pop(sc_txq_t *q, sc_midi_msg_t *out);

size_t sc_txq_count(const sc_txq_t *q);

#ifdef __cplusplus
}
#endif

#endif /* SC_MIDI_H */
