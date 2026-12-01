import pytest
from live_view import parse_frame


def test_chord_and_current_pitch():
    frame = parse_frame(b"~V1 1 0 0 0 64 60 64 67 72 76 79\r\n")
    assert frame == {
        "status": "live",
        "mode": 1,
        "chord": 0,
        "shift": 0,
        "minor": 0,
        "pitch": 64,
        "notes": [60, 64, 67, 72, 76, 79],
    }
    assert parse_frame(b"~V1 0 -1 0 1 -1 -1 -1 -1 -1 -1 -1")["notes"] == [-1] * 6


@pytest.mark.parametrize(
    "line",
    [
        b"ESP boot",
        b"~V1 2 0",
        b"~V1 1 0 0 0 x 60 64 67 72 76 79",
        b"~V1 1 7 0 0 64 60 64 67 72 76 79",
        b"~V1 1 0 0 0 64 60 64 67 128 76 79",
    ],
)
def test_invalid_frame_is_ignored(line):
    assert parse_frame(line) is None
