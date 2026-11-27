#!/usr/bin/env python3
"""BLE MIDI monitor for the SevenChord bench (Windows, Linux or macOS).

Finds the device by name, connects, enables notifications on the BLE-MIDI I/O
characteristic, decodes the BLE-MIDI event packets and keeps a model of what a
synthesizer would be sounding, so stuck notes are detected without reading hex
by hand. It never writes to the device.

Requires `bleak` (pip install bleak==3.1.0), ideally in a virtual environment.
The phone must be disconnected first: a BLE peripheral serves one central.

Examples:
    python tools/ble_midi_monitor.py --seconds 60
    python tools/ble_midi_monitor.py --seconds 1800 --quiet --log bench.log
"""

from __future__ import annotations

import argparse
import asyncio
import sys
import time
from dataclasses import dataclass, field

from bleak import BleakClient, BleakScanner

SERVICE_UUID = "03b80e5a-ede8-4b33-a751-6ce34ec4c700"
CHAR_UUID = "7772e5db-3868-4112-a1a9-f2669d106bf3"

CC_VOLUME = 7
CC_ALL_NOTES_OFF = 123


@dataclass
class Message:
    kind: str  # note_on, note_off, cc, program, pitch_bend, other
    channel: int
    d1: int
    d2: int


def decode_packet(data: bytes) -> list[tuple[int, Message]]:
    """Decode one BLE-MIDI event packet into (timestamp_ms, message) pairs.

    Packet: header (bit 7 set, 6 high timestamp bits), then for each message a
    timestamp byte (bit 7 set, 7 low bits) followed by a status byte or, with
    running status, only data bytes. SysEx is skipped.
    """
    out: list[tuple[int, Message]] = []
    if len(data) < 3 or not data[0] & 0x80:
        return out
    ts_high = data[0] & 0x3F
    i = 1
    running: int | None = None
    while i < len(data):
        if not data[i] & 0x80:  # stray data byte: cannot be placed, stop
            break
        ts = (ts_high << 7) | (data[i] & 0x7F)
        i += 1
        if i >= len(data):
            break
        if data[i] & 0x80:
            status = data[i]
            i += 1
            if status >= 0xF0:  # system messages / SysEx are not used by SevenChord
                while i < len(data) and not data[i] & 0x80:
                    i += 1
                continue
            running = status
        elif running is None:
            break
        else:
            status = running
        ch = status & 0x0F
        kind_nibble = status & 0xF0
        need = 1 if kind_nibble in (0xC0, 0xD0) else 2
        args = []
        while len(args) < need and i < len(data) and not data[i] & 0x80:
            args.append(data[i])
            i += 1
        if len(args) < need:
            break
        d1 = args[0]
        d2 = args[1] if need == 2 else 0
        if kind_nibble == 0x90 and d2 > 0:
            kind = "note_on"
        elif kind_nibble == 0x80 or kind_nibble == 0x90:
            kind = "note_off"
        elif kind_nibble == 0xB0:
            kind = "cc"
        elif kind_nibble == 0xC0:
            kind = "program"
        elif kind_nibble == 0xE0:
            kind = "pitch_bend"
        else:
            kind = "other"
        out.append((ts, Message(kind, ch, d1, d2)))
    return out


@dataclass
class HostModel:
    """What a synthesizer would be sounding (pessimistic: nothing is silenced by a link loss)."""

    sounding: dict[tuple[int, int], int] = field(default_factory=dict)
    counts: dict[str, int] = field(
        default_factory=lambda: {
            "note_on": 0,
            "note_off": 0,
            "cc": 0,
            "program": 0,
            "pitch_bend": 0,
            "other": 0,
            "all_notes_off": 0,
            "orphan_off": 0,
            "closed_by_cc123": 0,
            "notifications": 0,
        }
    )
    volume: int | None = None
    program: int | None = None

    def apply(self, m: Message) -> None:
        self.counts[m.kind] += 1
        key = (m.channel, m.d1)
        if m.kind == "note_on":
            self.sounding[key] = self.sounding.get(key, 0) + 1
        elif m.kind == "note_off":
            if self.sounding.get(key, 0) > 0:
                self.sounding[key] -= 1
            else:
                self.counts["orphan_off"] += 1
        elif m.kind == "cc" and m.d1 == CC_ALL_NOTES_OFF:
            self.counts["all_notes_off"] += 1
            for k in list(self.sounding):
                if k[0] == m.channel and self.sounding[k] > 0:
                    self.counts["closed_by_cc123"] += self.sounding[k]
                    self.sounding[k] = 0
        elif m.kind == "cc" and m.d1 == CC_VOLUME:
            self.volume = m.d2
        elif m.kind == "program":
            self.program = m.d1

    def active(self) -> int:
        return sum(self.sounding.values())


def describe(m: Message) -> str:
    if m.kind in ("note_on", "note_off"):
        return f"{m.kind.upper():9s} ch{m.channel} note {m.d1:3d} vel {m.d2:3d}"
    if m.kind == "cc":
        label = {CC_VOLUME: "volume", CC_ALL_NOTES_OFF: "ALL NOTES OFF"}.get(m.d1, "")
        return f"CC        ch{m.channel} cc {m.d1:3d} = {m.d2:3d} {label}"
    if m.kind == "program":
        return f"PROGRAM   ch{m.channel} program {m.d1}"
    return f"{m.kind.upper():9s} ch{m.channel} {m.d1} {m.d2}"


async def find_device(name: str, timeout: float):
    def match(device, adv):
        local = adv.local_name or device.name or ""
        return local == name or SERVICE_UUID in [u.lower() for u in (adv.service_uuids or [])]

    return await BleakScanner.find_device_by_filter(match, timeout=timeout)


async def run(args: argparse.Namespace) -> int:
    log_file = open(args.log, "w", encoding="utf-8") if args.log else None

    def out(text: str) -> None:
        print(text, flush=True)
        if log_file:
            log_file.write(text + "\n")
            log_file.flush()

    out(f"scanning for '{args.name}' (up to {args.scan_timeout:.0f} s; the phone must be disconnected)...")
    device = await find_device(args.name, args.scan_timeout)
    if device is None:
        out("FAIL: device not found. Is it advertising and disconnected from the phone?")
        return 2
    out(f"found {device.name or args.name} [{device.address}]")

    model = HostModel()
    t0 = time.monotonic()
    disconnected = asyncio.Event()

    def on_notify(_char, data: bytearray) -> None:
        model.counts["notifications"] += 1
        now = time.monotonic() - t0
        for ts, m in decode_packet(bytes(data)):
            model.apply(m)
            if not args.quiet:
                out(f"{now:9.3f}s  ts={ts:5d}  {describe(m)}")

    def on_disconnect(_client) -> None:
        out(f"{time.monotonic() - t0:9.3f}s  link lost")
        disconnected.set()

    # Windows caches the GATT database of devices it has seen; ask for a fresh discovery.
    async with BleakClient(
        device, disconnected_callback=on_disconnect, winrt=dict(use_cached_services=False)
    ) as client:
        out(f"connected (MTU {client.mtu_size}); services: " + ", ".join(s.uuid for s in client.services))
        if client.services.get_characteristic(CHAR_UUID) is None:
            out("FAIL: the BLE-MIDI characteristic is not exposed by this device")
            return 3
        out("enabling notifications")
        await client.start_notify(CHAR_UUID, on_notify)
        t_start = time.monotonic()
        out(f"monitoring for {args.seconds:.0f} s")
        try:
            await asyncio.wait_for(disconnected.wait(), timeout=args.seconds)
        except TimeoutError:
            pass
        elapsed = time.monotonic() - t_start
        if client.is_connected:
            try:
                await client.stop_notify(CHAR_UUID)
            except Exception as exc:  # noqa: BLE001 - report and carry on
                out(f"note: stop_notify failed: {exc}")

    c = model.counts
    out("--- summary ---")
    out(f"monitored for {elapsed:.1f} s; notifications received: {c['notifications']}")
    out(
        f"note_on={c['note_on']} note_off={c['note_off']} cc={c['cc']} program={c['program']} "
        f"all_notes_off={c['all_notes_off']} orphan_off={c['orphan_off']} closed_by_cc123={c['closed_by_cc123']}"
    )
    out(f"last volume (CC 7)={model.volume} last program={model.program}")
    out(f"notes still sounding at the end: {model.active()}")
    rc = 0
    if args.require_messages and c["notifications"] == 0:
        out("FAIL: no notification was received")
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
    p.add_argument("--name", default="SevenChord", help="advertised device name (default SevenChord)")
    p.add_argument("--seconds", type=float, default=60.0, help="monitoring time after connecting (default 60)")
    p.add_argument("--scan-timeout", type=float, default=20.0, help="how long to look for the device")
    p.add_argument("--quiet", action="store_true", help="do not print every message, only the summary")
    p.add_argument("--require-messages", action="store_true", help="fail if no notification arrives")
    p.add_argument("--log", help="also write the output to this file")
    args = p.parse_args()
    if args.seconds <= 0:
        p.error("--seconds must be positive (the monitor is always time-limited)")
    try:
        return asyncio.run(run(args))
    except KeyboardInterrupt:
        return 130


if __name__ == "__main__":
    sys.exit(main())
