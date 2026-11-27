#!/usr/bin/env python3
"""MIDI monitor through the Windows MIDI stack (WinRT Windows.Devices.Midi).

Use this when Windows already has the SevenChord paired as a Bluetooth MIDI device (Settings >
Bluetooth & devices; it then shows up as "SevenChord (Bluetooth MIDI IN)"). Windows owns the
BLE-MIDI service in that case, so the raw BLE client tools/ble_midi_monitor.py cannot read it.
Opening the MIDI input port makes Windows connect to the board and enable its notifications,
which is exactly the path MIDIberry or a DAW uses.

It decodes the messages Windows delivers, keeps the same "what is sounding" model as the BLE
monitor and prints a summary with PASS/FAIL for stuck notes. Read-only and always time-limited.

Requires (in a virtual environment): bleak==3.1.0 and winrt-Windows.Devices.Midi (+ the
Enumeration and Storage.Streams bindings that bleak already pulls in).

Example:
    python tools/win_midi_monitor.py --seconds 120 --quiet --log bench.log
"""

from __future__ import annotations

import argparse
import asyncio
import queue
import sys
import time

from ble_midi_monitor import HostModel, Message, describe

if sys.platform != "win32":
    sys.exit("win_midi_monitor.py needs Windows. Use ble_midi_monitor.py on other systems.")

from winrt.windows.devices.enumeration import DeviceInformation  # noqa: E402
from winrt.windows.devices.midi import MidiInPort  # noqa: E402


def decode_raw(raw: bytes) -> Message | None:
    if len(raw) < 2 or raw[0] < 0x80 or raw[0] >= 0xF0:
        return None
    status = raw[0]
    d1 = raw[1] & 0x7F
    d2 = (raw[2] & 0x7F) if len(raw) > 2 else 0
    ch = status & 0x0F
    nib = status & 0xF0
    if nib == 0x90 and d2 > 0:
        kind = "note_on"
    elif nib in (0x80, 0x90):
        kind = "note_off"
    elif nib == 0xB0:
        kind = "cc"
    elif nib == 0xC0:
        kind = "program"
    elif nib == 0xE0:
        kind = "pitch_bend"
    else:
        kind = "other"
    return Message(kind, ch, d1, d2)


async def run(args: argparse.Namespace) -> int:
    log_file = open(args.log, "w", encoding="utf-8") if args.log else None

    def out(text: str) -> None:
        print(text, flush=True)
        if log_file:
            log_file.write(text + "\n")
            log_file.flush()

    devices = await DeviceInformation.find_all_async_aqs_filter(MidiInPort.get_device_selector())
    inputs = [(d.name, d.id) for d in devices]
    if args.list:
        for name, _ in inputs:
            print(name)
        return 0
    matches = [(n, i) for n, i in inputs if args.name.lower() in n.lower()]
    if not matches:
        out(f"FAIL: no MIDI input matching '{args.name}'. Inputs: " + (", ".join(n for n, _ in inputs) or "(none)"))
        out("Pair the board in Windows Settings > Bluetooth & devices first.")
        return 2
    name, dev_id = matches[0]
    out(f"opening MIDI input: {name}")

    try:  # opening makes Windows connect to the board; never wait forever for it
        port = await asyncio.wait_for(MidiInPort.from_id_async(dev_id), timeout=args.open_timeout)
    except TimeoutError:
        out(
            f"FAIL: Windows did not open the port within {args.open_timeout:.0f} s. A stale pairing is the usual "
            "cause: remove the device in Windows Settings > Bluetooth & devices and pair it again."
        )
        return 4
    if port is None:
        out("FAIL: Windows could not open the port (is MIDIberry or another app using it?)")
        return 3

    events: queue.Queue[tuple[float, bytes]] = queue.Queue()
    t0 = time.monotonic()

    def on_message(_sender, margs) -> None:  # called on a Windows thread: only queue the data
        events.put((time.monotonic() - t0, bytes(margs.message.raw_data)))

    token = port.add_message_received(on_message)
    model = HostModel()
    out(f"monitoring for {args.seconds:.0f} s (Windows connects to the board when the port opens)")
    try:
        while time.monotonic() - t0 < args.seconds:
            try:
                ts, raw = events.get_nowait()
            except queue.Empty:
                await asyncio.sleep(0.05)
                continue
            m = decode_raw(raw)
            if m is None:
                continue
            model.counts["notifications"] += 1  # here: messages delivered by Windows
            model.apply(m)
            if not args.quiet:
                out(f"{ts:9.3f}s  {describe(m)}")
    except KeyboardInterrupt:
        out("interrupted")
    finally:
        elapsed = time.monotonic() - t0
        port.remove_message_received(token)
        port.close()

    c = model.counts
    out("--- summary ---")
    out(f"monitored for {elapsed:.1f} s; messages delivered by Windows: {c['notifications']}")
    out(
        f"note_on={c['note_on']} note_off={c['note_off']} cc={c['cc']} program={c['program']} "
        f"all_notes_off={c['all_notes_off']} orphan_off={c['orphan_off']} closed_by_cc123={c['closed_by_cc123']}"
    )
    out(f"last volume (CC 7)={model.volume} last program={model.program}")
    out(f"notes still sounding at the end: {model.active()}")
    rc = 0
    if args.require_messages and c["notifications"] == 0:
        out("FAIL: no message was received")
        rc = 1
    if model.active() != 0:
        stuck = ", ".join(f"ch{k[0]}/{k[1]}" for k, v in model.sounding.items() if v > 0)
        out(f"FAIL: stuck notes: {stuck}")
        rc = 1
    if c["orphan_off"] != 0:
        out(f"FAIL: {c['orphan_off']} Note Off for a note that was not sounding")
        rc = 1
    if rc == 0:
        out("PASS: no stuck notes" + (" and messages received" if args.require_messages else ""))
    if log_file:
        log_file.close()
    return rc


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--name", default="SevenChord", help="part of the MIDI input name (default SevenChord)")
    p.add_argument("--seconds", type=float, default=60.0, help="monitoring time (default 60)")
    p.add_argument("--quiet", action="store_true", help="only the summary")
    p.add_argument("--require-messages", action="store_true", help="fail if no message arrives")
    p.add_argument("--log", help="also write the output to this file")
    p.add_argument("--open-timeout", type=float, default=30.0, help="seconds to wait for Windows to open the port")
    p.add_argument("--list", action="store_true", help="list the MIDI inputs and exit")
    args = p.parse_args()
    if args.seconds <= 0:
        p.error("--seconds must be positive (the monitor is always time-limited)")
    return asyncio.run(run(args))


if __name__ == "__main__":
    sys.exit(main())
