"""Tests of the serial MIDI mirror parser and of the synthesizer adapter in tools/serial_midi_synth.py."""

import sys
import types

import pytest
import serial_midi_synth as sms


@pytest.mark.parametrize(
    ("line", "expected"),
    [
        ("~M 90 3C 64", bytes([0x90, 0x3C, 0x64])),
        ("~M 80 3C 00", bytes([0x80, 0x3C, 0x00])),
        ("~M B0 7B 00", bytes([0xB0, 0x7B, 0x00])),
        ("~M B0 07 6C", bytes([0xB0, 0x07, 0x6C])),
        ("~M C0 00", bytes([0xC0, 0x00])),
        ("~M 90 3C 64\r", bytes([0x90, 0x3C, 0x64])),
    ],
)
def test_valid_mirror_lines(line, expected):
    assert sms.parse_line(line) == expected


@pytest.mark.parametrize(
    "line",
    [
        "",
        "garbage",
        "~M",
        "~M 90 3C",  # Note On needs two data bytes
        "~M C0 00 00",  # Program Change takes one
        "~M 90 80 64",  # data byte above 127
        "~M 10 3C 64",  # not a status byte
        "~M F0 3C 64",  # system messages are not part of the stream
        "~M 90 3c 64",  # the firmware prints upper-case hex
        "I (123) sc_midi_tx: ~M 90 3C 64",  # a log line that contains one
        "~M 90 3C 64 00",  # too long
    ],
)
def test_invalid_lines_are_rejected(line):
    assert sms.parse_line(line) is None


def test_selftest_passes():
    assert sms.selftest() == 0


class FakeMessage:
    def __init__(self, *args):
        self.args = args


def fake_midi_module():
    mod = types.ModuleType("winrt.windows.devices.midi")
    for name in (
        "MidiNoteOnMessage",
        "MidiNoteOffMessage",
        "MidiControlChangeMessage",
        "MidiProgramChangeMessage",
    ):
        mod.__dict__[name] = type(name, (FakeMessage,), {})
    return mod


@pytest.fixture
def synth(monkeypatch):
    """A Synth wired to a fake WinRT module; the fake MIDI port records what it is sent."""
    midi = fake_midi_module()
    for name in ("winrt", "winrt.windows", "winrt.windows.devices"):
        monkeypatch.setitem(sys.modules, name, types.ModuleType(name))
    monkeypatch.setitem(sys.modules, "winrt.windows.devices.midi", midi)
    sys.modules["winrt.windows.devices"].midi = midi

    sent = []
    port = types.SimpleNamespace(send_message=sent.append)
    monkeypatch.setattr(sms, "open_synth", lambda: port)
    s = sms.Synth()
    s.sent = sent
    return s


def test_note_on_and_off_are_mapped(synth):
    synth.send(bytes([0x93, 60, 100]))
    synth.send(bytes([0x83, 60, 0]))
    assert [type(m).__name__ for m in synth.sent] == ["MidiNoteOnMessage", "MidiNoteOffMessage"]
    assert synth.sent[0].args == (3, 60, 100)


def test_note_on_with_zero_velocity_becomes_a_note_off(synth):
    synth.send(bytes([0x90, 60, 0]))
    assert type(synth.sent[0]).__name__ == "MidiNoteOffMessage"


def test_controller_and_program_messages(synth):
    synth.send(bytes([0xB0, 7, 100]))
    synth.send(bytes([0xC1, 5]))
    assert type(synth.sent[0]).__name__ == "MidiControlChangeMessage" and synth.sent[0].args == (0, 7, 100)
    assert type(synth.sent[1]).__name__ == "MidiProgramChangeMessage" and synth.sent[1].args == (1, 5)


def test_unsupported_messages_are_ignored(synth):
    synth.send(bytes([0xE0, 0, 64]))  # pitch bend is not used by SevenChord
    assert synth.sent == []


def test_all_notes_off_goes_to_every_channel(synth):
    synth.all_notes_off()
    assert len(synth.sent) == 16
    assert {m.args[0] for m in synth.sent} == set(range(16))
    assert all(m.args[1:] == (123, 0) for m in synth.sent)
