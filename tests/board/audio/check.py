"""Check a SevenChord audio bench serial capture (UTF-8, 115200 baud)."""

import re
import sys
from pathlib import Path

# Consecutive equal pitches can share a viewer frame across a short articulation gap.
OPENING_PHRASES = {"bells": [76, 79, 72, 74, 76], "silent_night": [79, 81, 79, 76] * 2}
# Expected pitch changes on the live viewer (adjacent repeated notes collapse).
BELLS_HALF = [76, 79, 72, 74, 76, 77, 76]
FULL_PHRASES = {
    "bells": BELLS_HALF + [74, 76, 74, 79] + BELLS_HALF + [79, 77, 74, 72],
    "silent_night": [79, 81, 79, 76] * 2
    + [86, 83, 84, 79]
    + [81, 84, 83, 81, 79, 81, 79, 76] * 2
    + [86, 89, 86, 83, 84, 88, 84, 79, 76, 79, 77, 74, 72],
}
LEVELS = {
    "chord_max": (72, 76, 79),
    "chord_lower": (72, 76, 79),
    "note_lower": (72,),
    "note_max": (72,),
}


def check(text: str) -> dict[str, float]:
    if "audio_bench: begin" not in text or "audio_bench: complete" not in text:
        raise ValueError("Incomplete bench run")
    run = text.split("audio_bench: begin", 1)[1].split("audio_bench: complete", 1)[0]
    phrases = FULL_PHRASES if run.startswith(" score_v2") else OPENING_PHRASES
    if re.search(r"audio DMA write|Guru Meditation|BROWN-OUT|abort\(\)", run, re.I):
        raise ValueError("Board or I2S error during playback")
    levels: dict[str, float] = {}
    pitches: tuple[int, ...] = ()
    phrase = ""
    melody: list[int] = []
    finished: set[str] = set()
    for line in run.splitlines():
        marker = re.search(r"audio_bench: (start|end) (bells|silent_night)", line)
        if marker:
            action, name = marker.groups()
            if action == "start":
                phrase = name
                melody = []
            else:
                if phrase != name or melody != phrases[name] or pitches:
                    raise ValueError(f"{name}: pitches {melody}, ending with {pitches}")
                finished.add(name)
                phrase = ""
        if line.startswith("~V1 "):
            fields = line.split()
            if len(fields) != 12:
                raise ValueError(f"Incomplete viewer frame: {line}")
            pitches = tuple(n for item in fields[6:] if (n := int(item)) >= 0)
            if phrase and pitches:
                if len(pitches) != 1:
                    raise ValueError(f"{phrase}: expected one voice, got {pitches}")
                if not melody or melody[-1] != pitches[0]:
                    melody.append(pitches[0])
        meter = re.search(r"audio_bench: (\w+) frames=(\d+) ac_rms=([\d.]+)", line)
        if meter:
            stage, frames, rms = meter.groups()
            if stage in levels or int(frames) != 48000:
                raise ValueError(f"Invalid window: {line}")
            if stage in LEVELS and pitches != LEVELS[stage]:
                raise ValueError(f"{stage}: expected {LEVELS[stage]}, got {pitches}")
            levels[stage] = float(rms)
    if levels.keys() != LEVELS.keys() | phrases.keys() | {"rest"} or finished != set(phrases):
        raise ValueError("Missing measurements or unfinished melody")
    if pitches or levels["rest"] != 0 or any(levels[name] <= 0 for name in phrases):
        raise ValueError("Unexpected sound at rest or silent melody")
    for mode, minimum in (("note", 26.0), ("chord", 19.0)):
        full = levels[f"{mode}_max"]
        if full <= minimum or not 0.45 < levels[f"{mode}_lower"] / full < 0.55:
            raise ValueError(f"{mode}: unexpected volume response")
    return levels


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python check.py CAPTURE.txt")
    try:
        result = check(Path(sys.argv[1]).read_text(encoding="utf-8-sig"))
    except (ValueError, OSError) as exc:
        raise SystemExit(f"FAIL: {exc}") from exc
    print("PASS:", result)
