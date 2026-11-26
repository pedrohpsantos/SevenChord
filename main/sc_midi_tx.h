/*
 * MIDI transmit task and local sound. It owns the bounded transmit queue
 * (sc_txq: Note On may be dropped, Note Off / CC / Program Change never are),
 * sends batches over BLE MIDI (espressif/ble_midi, one notification per
 * batch) and feeds the arpeggiator that drives the buzzer. With
 * SEVENCHORD_BLE off (QEMU profile) the encoded messages are logged instead.
 */
#ifndef SC_MIDI_TX_H
#define SC_MIDI_TX_H

#include <stdbool.h>

#include "esp_err.h"
#include "sc_midi.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t sc_midi_tx_start(void);

/** Queue a message for transmission and for the buzzer. Any task; never blocks for long. */
void sc_midi_tx_submit(const sc_midi_msg_t *msg);

/** Tell the transmit task whether a host can currently receive MIDI. Called by the engine task. */
void sc_midi_tx_set_link(bool up);

/**
 * Remember the creation time (sc_now_us) of the input event whose messages are about to be
 * submitted. Used only for the internal latency statistics (SEVENCHORD_DIAG_INPUT_LOG).
 */
void sc_midi_tx_mark_input(uint32_t t_us);

#ifdef __cplusplus
}
#endif

#endif /* SC_MIDI_TX_H */
