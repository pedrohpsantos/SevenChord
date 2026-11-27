#!/usr/bin/env python3
"""Play the SevenChord on the PC without Bluetooth: USB serial MIDI mirror -> Windows synthesizer.

The firmware (CONFIG_SEVENCHORD_SERIAL_MIDI, on by default) prints one line per MIDI message on
the USB serial port, "~M 90 3C 64" (hex status and data bytes). This tool reads those lines and
sends the messages to the Microsoft GS Wavetable Synth through WinRT (Windows.Devices.Midi), so
the chords can be heard on the PC speakers. It only reads the port (no reset of the board).

Needs, in a virtual environment: pyserial==3.5 and the winrt packages (dev.ps1 pc-synth creates it).

Examples:
    python tools/serial_midi_synth.py --port COM3 --seconds 600
    python tools/serial_midi_synth.py --test-chord      # plays C major, to check the PC's sound
    python tools/serial_midi_synth.py --selftest        # decoder tests, no hardware needed
"""

from __future__ import annotations

import argparse
import re
import sys
import time

LINE_RE = re.compile(r"^~M ((?:[0-9A-F]{2})(?: [0-9A-F]{2}){1,2})$")


def parse_line(text: str) -> bytes | None:
    """Decode one mirror line into raw MIDI bytes, or None for anything that is not a valid one."""
    m = LINE_RE.match(text.strip())
    if not m:
        return None
    raw = bytes(int(x, 16) for x in m.group(1).split())
    status = raw[0]
    if status < 0x80 or status >= 0xF0:
        return None
    kind = status & 0xF0
    want = 2 if kind in (0xC0, 0xD0) else 3
    if len(raw) != want or any(b > 0x7F for b in raw[1:]):
        return None
    return raw


def selftest() -> int:
    ok = True

    def check(cond: bool, what: str) -> None:
        nonlocal ok
        if not cond:
            ok = False
            print("FAIL:", what)

    check(parse_line("~M 90 3C 64") == bytes([0x90, 0x3C, 0x64]), "note on")
    check(parse_line("~M 80 3C 00") == bytes([0x80, 0x3C, 0x00]), "note off")
    check(parse_line("~M B0 7B 00") == bytes([0xB0, 0x7B, 0x00]), "all notes off")
    check(parse_line("~M B0 07 64") == bytes([0xB0, 0x07, 0x64]), "volume")
    check(parse_line("~M C0 00") == bytes([0xC0, 0x00]), "program change (2 bytes)")
    check(parse_line("~M C0 00 00") is None, "program change with 3 bytes is refused")
    check(parse_line("~M 90 3C") is None, "note on with 2 bytes is refused")
    check(parse_line("~M 90 80 64") is None, "data byte above 127 is refused")
    check(parse_line("~M 10 3C 64") is None, "data byte used as status is refused")
    check(parse_line("~M F0 3C 64") is None, "system message is refused")
    check(parse_line("I (123) sc_midi_tx: ~M 90 3C 64") is None, "log text with a mirror inside")
    check(parse_line("~M 90 3c 64") is None, "lower case hex is not what the firmware prints")
    check(parse_line("garbage \x00\xff") is None, "garbage")
    check(parse_line("~M 90 3C 64\r") == bytes([0x90, 0x3C, 0x64]), "trailing CR is tolerated")
    print("selftest:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


def open_synth():
    if sys.platform != "win32":
        sys.exit("serial_midi_synth.py plays through the Windows synthesizer; it needs Windows.")
    import asyncio

    from winrt.windows.devices.midi import MidiSynthesizer

    async def create():  # create_async() returns a WinRT operation, which asyncio.run does not accept
        return await MidiSynthesizer.create_async()

    return asyncio.run(create())


class Synth:
    def __init__(self) -> None:
        from winrt.windows.devices import midi

        self._midi = midi
        self._synth = open_synth()

    def send(self, raw: bytes) -> None:
        m = self._midi
        ch = raw[0] & 0x0F
        kind = raw[0] & 0xF0
        if kind == 0x90 and raw[2] > 0:
            msg = m.MidiNoteOnMessage(ch, raw[1], raw[2])
        elif kind in (0x80, 0x90):
            msg = m.MidiNoteOffMessage(ch, raw[1], raw[2])
        elif kind == 0xB0:
            msg = m.MidiControlChangeMessage(ch, raw[1], raw[2])
        elif kind == 0xC0:
            msg = m.MidiProgramChangeMessage(ch, raw[1])
        else:
            return
        self._synth.send_message(msg)

    def all_notes_off(self) -> None:
        for ch in range(16):
            self.send(bytes([0xB0 | ch, 123, 0]))


def test_chord() -> int:
    synth = Synth()
    synth.send(bytes([0xC0, 0x00]))
    synth.send(bytes([0xB0, 0x07, 100]))
    for note in (60, 64, 67):
        synth.send(bytes([0x90, note, 100]))
        time.sleep(0.25)
    time.sleep(1.2)
    synth.all_notes_off()
    print("played C major on the Windows synthesizer (nothing to check on screen: listen)")
    return 0


def run(args: argparse.Namespace) -> int:
    import serial

    synth = Synth()
    synth.send(bytes([0xC0, 0x00]))  # the firmware sends these only when a BLE host connects
    synth.send(bytes([0xB0, 0x07, 100]))

    ser = serial.Serial()
    ser.port = args.port
    ser.baudrate = 115200
    ser.timeout = 0.2
    ser.dtr = False  # keep the board out of reset
    ser.rts = False
    ser.open()
    print(f"listening on {args.port} for {args.seconds:.0f} s; play the instrument (Ctrl+C to stop)", flush=True)
    n = bad = 0
    end = time.monotonic() + args.seconds
    try:
        while time.monotonic() < end:
            raw = ser.readline()
            if not raw:
                continue
            text = raw.decode("ascii", errors="replace").rstrip()
            msg = parse_line(text)
            if msg is None:
                if args.show_log and text:
                    print(text, flush=True)
                elif text.startswith("~M"):
                    bad += 1
                continue
            n += 1
            synth.send(msg)
            if args.verbose:
                print(" ".join(f"{b:02X}" for b in msg), flush=True)
    except KeyboardInterrupt:
        print("interrupted")
    finally:
        synth.all_notes_off()  # never leave a note ringing
        ser.close()
    print(f"messages played: {n}; malformed mirror lines ignored: {bad}")
    return 0


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--port", default="COM3")
    p.add_argument("--seconds", type=float, default=1800.0, help="how long to listen (default 1800)")
    p.add_argument("--show-log", action="store_true", help="also print the board's log lines")
    p.add_argument("--verbose", action="store_true", help="print every MIDI message played")
    p.add_argument("--test-chord", action="store_true", help="play C major to check the PC's sound, then exit")
    p.add_argument("--selftest", action="store_true", help="run the decoder tests and exit")
    args = p.parse_args()
    if args.selftest:
        return selftest()
    if args.seconds <= 0:
        p.error("--seconds must be positive (the tool is always time-limited)")
    if args.test_chord:
        return test_chord()
    return run(args)


if __name__ == "__main__":
    sys.exit(main())
