import pytest
from live_view import format_jingle_command, is_allowed_origin, parse_frame


def test_chord_and_current_pitch_legacy_12_fields():
    frame = parse_frame(b"~V1 1 0 0 0 64 60 64 67 72 76 79\r\n")
    assert frame == {
        "status": "live",
        "mode": 1,
        "chord": 0,
        "shift": 0,
        "minor": 0,
        "pitch": 64,
        "notes": [60, 64, 67, 72, 76, 79],
        "jingle": -1,
        "repeat": 0,
    }
    assert parse_frame(b"~V1 0 -1 0 1 -1 -1 -1 -1 -1 -1 -1")["notes"] == [-1] * 6


def test_frame_with_jingle_and_repeat_14_fields():
    frame = parse_frame(b"~V1 2 4 0 0 67 67 -1 -1 -1 -1 -1 0 1\n")
    assert frame == {
        "status": "live",
        "mode": 2,
        "chord": 4,
        "shift": 0,
        "minor": 0,
        "pitch": 67,
        "notes": [67, -1, -1, -1, -1, -1],
        "jingle": 0,
        "repeat": 1,
    }


@pytest.mark.parametrize(
    "line",
    [
        b"ESP boot",
        b"~V1 2 0",
        b"~V1 1 0 0 0 x 60 64 67 72 76 79",
        b"~V1 1 7 0 0 64 60 64 67 72 76 79",
        b"~V1 1 0 0 0 64 60 64 67 128 76 79",
        b"~V1 1 0 0 0 64 60 64 67 72 76 79 0",  # 13 fields invalid
        b"~V1 1 0 0 0 64 60 64 67 72 76 79 0 2",  # repeat must be 0/1
        b"~V1 1 0 0 0 64 60 64 67 72 76 79 9 0",  # jingle out of bounds
    ],
)
def test_invalid_frame_is_ignored(line):
    assert parse_frame(line) is None


def test_format_jingle_command():
    assert format_jingle_command({"action": "play", "song": 0, "repeat": True}) == b"~J 0 1\n"
    assert format_jingle_command({"action": "play", "song": 0, "repeat": False}) == b"~J 0 0\n"
    assert format_jingle_command({"action": "play", "song": 1, "repeat": False}) == b"~J 1 0\n"
    assert format_jingle_command({"action": "play", "song": 2, "repeat": True}) == b"~J 2 1\n"
    assert format_jingle_command({"action": "stop", "repeat": False}) == b"~J -1 0\n"
    assert format_jingle_command({"action": "stop", "repeat": True}) == b"~J -1 1\n"
    assert format_jingle_command({"action": "repeat", "repeat": True}) == b"~R 1\n"
    assert format_jingle_command({"action": "repeat", "repeat": False}) == b"~R 0\n"


@pytest.mark.parametrize(
    "payload",
    [
        None,
        "play",
        {},
        {"action": "play", "song": 3, "repeat": False},  # out of range for 3 songs
        {"action": "play", "song": -1, "repeat": False},
        {"action": "play", "song": True, "repeat": False},  # bool is not int song
        {"action": "play", "song": 0, "repeat": 1},  # repeat must be bool
        {"action": "delete", "song": 0, "repeat": False},
    ],
)
def test_format_jingle_command_rejects_invalid(payload):
    assert format_jingle_command(payload) is None


def test_allowed_origin():
    assert is_allowed_origin(None, 8765)
    assert is_allowed_origin("http://127.0.0.1:8765", 8765)
    assert is_allowed_origin("http://localhost:8765", 8765)
    assert not is_allowed_origin("https://evil.example", 8765)
    assert not is_allowed_origin("http://127.0.0.1:9999", 8765)
