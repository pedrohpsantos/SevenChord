"""Replay the real ESP32 trace and check that regressions are observable."""

import importlib.util
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("audio_check", ROOT / "tests/board/audio/check.py")
assert spec is not None and spec.loader is not None
checker = importlib.util.module_from_spec(spec)
spec.loader.exec_module(checker)
TRACE = (ROOT / "docs/engineering/evidencias/audio-esp32.txt").read_text(encoding="utf-8")


def test_recorded_board_run():
    assert checker.check(TRACE)["note_max"] > 26


@pytest.mark.parametrize(
    ("old", "new"),
    [
        ("note_lower frames=48000 ac_rms=14.234", "note_lower frames=48000 ac_rms=28.687"),
        ("end bells", "end silent_night"),
        ("chord_max frames=48000", "chord_max frames=48"),
        ("rest frames=48000 ac_rms=0.000", "rest frames=48000 ac_rms=1.000"),
        ("audio_bench: complete", "audio_bench: interrupted"),
    ],
)
def test_rejects_corrupted_capture(old, new):
    assert old in TRACE
    with pytest.raises(ValueError):
        checker.check(TRACE.replace(old, new))
