#!/usr/bin/env python3
"""Check a QEMU simulation log of the SevenChord firmware (the "oracle" of dev.ps1 sim and of the CI job).

The simulation transport logs every MIDI message the firmware "sent" ("SIM tx") and every one the
link-down state kept back ("SIM skip"). This tool replays them through a model of a synthesizer and
fails on anything that would leave a note stuck, on crashes, errors in the log and missing events.

The model is pessimistic: a host is not assumed to silence its notes when the link drops, so notes
held across a link loss must be closed by the All Notes Off (CC 123) the firmware sends on reconnection.

Usage:  python tools/sim_check.py build-qemu/sim-run.log [--seconds 90]
Exit code: 0 on PASS, 1 on FAIL.
"""

from __future__ import annotations

import argparse
import re
import sys
from collections import defaultdict
from dataclasses import dataclass, field

MESSAGE_RE = re.compile(r"SIM (tx|skip) ([0-9a-f]{2}) ([0-9a-f]{2}) ([0-9a-f]{2})")
CRASH_RE = re.compile(r"Guru Meditation|abort\(\)|Backtrace:|assert failed|Task watchdog|stack overflow|Rebooting")
CC_ALL_NOTES_OFF = 123
CC_VOLUME = 7

STAT_NAMES = (
    "NoteOn",
    "NoteOff",
    "OrphanOff",
    "AllNotesOff",
    "ProgramChange",
    "Volume",
    "ClosedByNoteOff",
    "ClosedByCC123",
    "OffLostToLinkDown",
    "SkippedOther",
    "ClosedLate",
)


@dataclass
class StreamResult:
    stats: dict[str, int] = field(default_factory=lambda: dict.fromkeys(STAT_NAMES, 0))
    stuck: list[str] = field(default_factory=list)
    active: int = 0


def check_stream(lines: list[str]) -> StreamResult:
    """Replay the logged MIDI through the synthesizer model."""
    sounding: dict[tuple[int, int], int] = defaultdict(int)
    lost: dict[tuple[int, int], int] = defaultdict(int)  # Note Off held back by the link-down state
    result = StreamResult()
    stats = result.stats

    for line in lines:
        m = MESSAGE_RE.search(line)
        if not m:
            continue
        skipped = m.group(1) == "skip"
        status, d1, d2 = (int(m.group(i), 16) for i in (2, 3, 4))
        kind = status & 0xF0
        ch = status & 0x0F
        key = (ch, d1)
        is_on = kind == 0x90 and d2 > 0
        is_off = kind == 0x80 or (kind == 0x90 and d2 == 0)

        if skipped:
            # Never reached the host. A Note Off lost to the link-down state does NOT silence the note:
            # only a later Note Off or the All Notes Off sent on reconnection can.
            if is_off and sounding[key] > 0:
                stats["OffLostToLinkDown"] += 1
                lost[key] += 1
            else:
                stats["SkippedOther"] += 1
            continue

        if is_on:
            stats["NoteOn"] += 1
            sounding[key] += 1
        elif is_off:
            stats["NoteOff"] += 1
            if sounding[key] > 0:
                sounding[key] -= 1
                stats["ClosedByNoteOff"] += 1
            else:
                stats["OrphanOff"] += 1
        elif kind == 0xB0 and d1 == CC_ALL_NOTES_OFF:
            stats["AllNotesOff"] += 1
            for k in [k for k in sounding if k[0] == ch and sounding[k] > 0]:
                stats["ClosedByCC123"] += sounding[k]
                excused = min(lost[k], sounding[k])  # Offs lost to the link-down state
                stats["ClosedLate"] += sounding[k] - excused  # anything else would have been stuck until now
                sounding[k] = 0
                lost[k] = 0
        elif kind == 0xB0 and d1 == CC_VOLUME:
            stats["Volume"] += 1
        elif kind == 0xC0:
            stats["ProgramChange"] += 1

    result.stuck = [f"ch{k[0]}/{k[1]}" for k, v in sounding.items() if v > 0]
    result.active = sum(sounding.values())
    return result


def check_log(lines: list[str], seconds: int = 0) -> list[str]:
    """Return the list of failures found in a simulation log (empty = PASS)."""
    failures: list[str] = []
    text = "\n".join(lines)
    if "SIM: script complete" not in text:
        failures.append(f"the script did not finish within {seconds} s ('SIM: script complete' missing)")
    for needle in ("instrument ready", "MIDI link up", "MIDI link down"):
        if needle not in text:
            failures.append(f"expected log line missing: '{needle}'")
    crash = [x for x in lines if CRASH_RE.search(x)]
    if crash:
        failures.append(f"crash or reboot markers found: {crash[0]}")
    errors = [x for x in lines if x.startswith("E (")]
    if errors:
        failures.append(f"{len(errors)} error log line(s), first: {errors[0]}")

    result = check_stream(lines)
    s = result.stats
    if s["NoteOn"] == 0:
        failures.append("no Note On was transmitted")
    if s["NoteOn"] > 0 and s["NoteOff"] == 0:
        failures.append("Note On without any Note Off")
    if s["AllNotesOff"] < 2:
        failures.append("expected All Notes Off (CC 123) on each reconnection")
    if s["ProgramChange"] < 2:
        failures.append("expected a Program Change on each reconnection")
    closed = s["ClosedByNoteOff"] + s["ClosedByCC123"]
    if s["NoteOn"] != closed + result.active:
        failures.append(
            f"accounting mismatch: {s['NoteOn']} Note On but {closed} closed and {result.active} still active"
        )
    if result.active != 0:
        failures.append(f"active notes at the end = {result.active}: {', '.join(result.stuck)}")
    if s["ClosedByCC123"] == 0:
        failures.append(
            "the All Notes Off safety net was never exercised (no note held across a link loss was closed by CC 123)"
        )
    if s["ClosedLate"] != 0:
        failures.append(
            f"{s['ClosedLate']} note(s) stayed stuck while the link was up and were only closed later by CC 123"
        )
    if s["OrphanOff"] != 0:
        failures.append(f"{s['OrphanOff']} Note Off for a note that was not sounding")
    return failures


def summary_lines(lines: list[str]) -> list[str]:
    result = check_stream(lines)
    s = result.stats
    return [
        "MIDI stream: " + " ".join(f"{k}={s[k]}" for k in STAT_NAMES),
        f"Accounting: NoteOn={s['NoteOn']} = closed by Note Off {s['ClosedByNoteOff']} "
        f"+ by CC 123 {s['ClosedByCC123']}; active at the end = {result.active} "
        f"(Note Off lost to link-down: {s['OffLostToLinkDown']})",
    ]


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("log", help="simulation log (for example build-qemu/sim-run.log)")
    p.add_argument("--seconds", type=int, default=0, help="time the run was given (only used in the message)")
    args = p.parse_args(argv)

    with open(args.log, encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    print(f"Simulation log: {args.log} ({len(lines)} lines)")
    for line in summary_lines(lines):
        print(line)
    failures = check_log(lines, args.seconds)
    if failures:
        for text in failures:
            print(f"FAIL: {text}")
        return 1
    print("PASS: boot, tasks, MIDI stream (no stuck notes), no crash, no error logs.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
