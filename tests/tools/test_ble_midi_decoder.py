"""Tests of the BLE-MIDI packet decoder and of the host model in tools/ble_midi_monitor.py."""

import pytest
from ble_midi_monitor import HostModel, Message, decode_packet, describe

HEADER = 0x80  # header byte with timestamp high bits 0
TS = 0x80  # timestamp byte with low bits 0


def decode(*data: int):
    return decode_packet(bytes(data))


def test_note_on_and_off():
    out = decode(HEADER, TS, 0x90, 60, 100, TS, 0x80, 60, 0)
    assert [m.kind for _, m in out] == ["note_on", "note_off"]
    assert out[0][1] == Message("note_on", 0, 60, 100)
    assert out[1][1] == Message("note_off", 0, 60, 0)


def test_note_on_with_zero_velocity_is_a_note_off():
    ((_, m),) = decode(HEADER, TS, 0x93, 64, 0)
    assert m.kind == "note_off" and m.channel == 3


def test_running_status_reuses_the_last_status_byte():
    out = decode(HEADER, TS, 0x90, 60, 100, TS, 64, 100, TS, 67, 100)
    assert [m.d1 for _, m in out] == [60, 64, 67]
    assert all(m.kind == "note_on" for _, m in out)


def test_program_change_has_a_single_data_byte():
    out = decode(HEADER, TS, 0xC0, 5, TS, 0xB0, 7, 100)
    assert out[0][1] == Message("program", 0, 5, 0)
    assert out[1][1] == Message("cc", 0, 7, 100)


def test_timestamp_combines_header_and_message_bytes():
    # header carries the 6 high bits, each message the 7 low bits
    ((ts, _),) = decode(0x80 | 0x01, 0x80 | 0x05, 0x90, 60, 100)
    assert ts == (1 << 7) | 5


def test_all_notes_off_and_volume_controllers():
    out = decode(HEADER, TS, 0xB0, 123, 0, TS, 0xB0, 7, 100)
    assert [(m.kind, m.d1, m.d2) for _, m in out] == [("cc", 123, 0), ("cc", 7, 100)]


@pytest.mark.parametrize(
    "packet",
    [
        b"",  # nothing
        bytes([HEADER]),  # header only
        bytes([HEADER, TS]),  # timestamp without a message
        bytes([0x10, TS, 0x90, 60, 100]),  # header without the high bit
        bytes([HEADER, TS, 0x90, 60]),  # truncated Note On
        bytes([HEADER, TS, 60, 100]),  # data bytes with no running status yet
    ],
)
def test_malformed_packets_decode_to_nothing(packet):
    assert decode_packet(packet) == []


def test_system_messages_are_skipped_without_losing_the_next_message():
    out = decode(HEADER, TS, 0xF0, 1, 2, 3, TS, 0x90, 60, 100)
    assert [m.kind for _, m in out] == ["note_on"]


def test_other_message_kinds_are_classified():
    out = decode(HEADER, TS, 0xE0, 0, 64, TS, 0xA0, 60, 10)
    assert [m.kind for _, m in out] == ["pitch_bend", "other"]


def test_host_model_tracks_sounding_notes_and_orphans():
    h = HostModel()
    h.apply(Message("note_on", 0, 60, 100))
    h.apply(Message("note_on", 0, 64, 100))
    assert h.active() == 2
    h.apply(Message("note_off", 0, 60, 0))
    assert h.active() == 1
    h.apply(Message("note_off", 0, 99, 0))  # never sounded
    assert h.counts["orphan_off"] == 1
    assert h.active() == 1


def test_host_model_all_notes_off_closes_only_its_channel():
    h = HostModel()
    h.apply(Message("note_on", 0, 60, 100))
    h.apply(Message("note_on", 1, 61, 100))
    h.apply(Message("cc", 0, 123, 0))
    assert h.counts["all_notes_off"] == 1 and h.counts["closed_by_cc123"] == 1
    assert h.active() == 1  # the note on channel 1 is still sounding


def test_host_model_remembers_volume_and_program():
    h = HostModel()
    h.apply(Message("cc", 0, 7, 108))
    h.apply(Message("program", 0, 12, 0))
    assert h.volume == 108 and h.program == 12


def test_describe_mentions_what_it_shows():
    assert "NOTE_ON" in describe(Message("note_on", 0, 60, 100))
    assert "volume" in describe(Message("cc", 0, 7, 100))
    assert "ALL NOTES OFF" in describe(Message("cc", 0, 123, 0))
