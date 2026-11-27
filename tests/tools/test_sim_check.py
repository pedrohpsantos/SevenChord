"""Tests of the simulation oracle (tools/sim_check.py), with negative controls.

An oracle that cannot fail is worthless, so every kind of defect it is meant to catch has a log here
that must be rejected, next to a minimal good log that must pass.
"""

import sim_check

HEAD = ["I (500) sevenchord: instrument ready", "I (900) sc_engine: MIDI link up"]
RESYNC = ["SIM tx b0 7b 00", "SIM tx c0 00 00", "SIM tx b0 07 64"]  # CC 123, Program Change, CC 7
DONE = ["SIM: script complete"]


def good_log():
    """Note held across a link loss: its Note Off is held back, the reconnection's CC 123 closes it."""
    return [
        *HEAD,
        *RESYNC,
        "SIM tx 90 3c 64",
        "SIM tx 80 3c 00",  # a note that ends normally
        "SIM tx 90 40 64",  # a note that rings when the link drops
        "I (3000) sc_engine: MIDI link down",
        "SIM skip 80 40 00",  # its Note Off could not be sent
        "I (4000) sc_engine: MIDI link up",
        *RESYNC,
        *DONE,
    ]


def check(lines):
    return sim_check.check_log(lines)


def test_good_log_passes():
    assert check(good_log()) == []


def test_accounting_of_the_good_log():
    r = sim_check.check_stream(good_log())
    s = r.stats
    assert s["NoteOn"] == 2 and s["NoteOff"] == 1
    assert s["ClosedByNoteOff"] == 1 and s["ClosedByCC123"] == 1
    assert s["OffLostToLinkDown"] == 1 and s["ClosedLate"] == 0 and s["OrphanOff"] == 0
    assert s["AllNotesOff"] == 2 and s["ProgramChange"] == 2 and s["Volume"] == 2
    assert r.active == 0 and r.stuck == []


# ---- negative controls: each of these must be rejected --------------------------------------------


def test_a_stuck_note_is_detected():
    log = [x for x in good_log() if x != "SIM skip 80 40 00"]
    log = [x for x in log if x != "SIM tx 80 3c 00"]  # and the first note is never closed either
    log.insert(len(HEAD) + len(RESYNC) + 3, "SIM tx 90 41 64")
    # the CC 123 of the reconnection still closes everything, so remove it to leave notes stuck
    last = len(log) - 1 - log[::-1].index("SIM tx b0 7b 00")
    del log[last]
    msgs = check(log)
    assert any("active notes at the end" in m for m in msgs)


def test_a_note_off_for_a_note_that_never_sounded_is_detected():
    log = [*good_log()[:-1], "SIM tx 80 50 00", *DONE]
    assert any("Note Off for a note that was not sounding" in m for m in check(log))


def test_a_note_closed_only_by_cc123_while_the_link_was_up_is_detected():
    # No Note Off was lost to the link-down state, yet the note is only closed by the next CC 123.
    log = [
        *HEAD,
        *RESYNC,
        "SIM tx 90 3c 64",
        "I (3000) sc_engine: MIDI link down",
        "I (4000) sc_engine: MIDI link up",
        *RESYNC,
        *DONE,
    ]
    assert any("stayed stuck while the link was up" in m for m in check(log))


def test_the_safety_net_must_be_exercised():
    log = [
        *HEAD,
        *RESYNC,
        "SIM tx 90 3c 64",
        "SIM tx 80 3c 00",
        "I (3000) sc_engine: MIDI link down",
        "I (4000) sc_engine: MIDI link up",
        *RESYNC,
        *DONE,
    ]
    assert any("safety net was never exercised" in m for m in check(log))


def test_missing_reconnection_events_are_detected():
    log = [*HEAD, "SIM tx 90 3c 64", "SIM tx 80 3c 00", "I (9) sc_engine: MIDI link down", *DONE]
    msgs = check(log)
    assert any("All Notes Off" in m for m in msgs)
    assert any("Program Change" in m for m in msgs)


def test_an_unfinished_script_is_detected():
    assert any("did not finish" in m for m in check(good_log()[:-1]))


def test_missing_boot_lines_are_detected():
    log = [x for x in good_log() if "instrument ready" not in x]
    assert any("'instrument ready'" in m for m in check(log))


def test_crash_markers_are_detected():
    for marker in (
        "Guru Meditation Error: Core 0 panic'ed",
        "Backtrace: 0x4008",
        "Task watchdog got triggered",
        "Rebooting...",
    ):
        assert any("crash or reboot" in m for m in check([*good_log(), marker])), marker


def test_error_log_lines_are_detected():
    log = [*good_log(), "E (1234) sc_midi_tx: BLE send failed"]
    assert any("error log line" in m for m in check(log))


def test_an_empty_log_fails_on_everything():
    msgs = check([])
    assert any("no Note On" in m for m in msgs)
    assert any("did not finish" in m for m in msgs)


def test_note_on_without_any_note_off_is_detected():
    log = [
        *HEAD,
        *RESYNC,
        "SIM tx 90 3c 64",
        "I (3) sc_engine: MIDI link down",
        "I (4) sc_engine: MIDI link up",
        *RESYNC,
        *DONE,
    ]
    assert any("Note On without any Note Off" in m for m in check(log))


def test_velocity_zero_note_on_counts_as_a_note_off():
    r = sim_check.check_stream(["SIM tx 90 3c 64", "SIM tx 90 3c 00"])
    assert r.stats["NoteOff"] == 1 and r.stats["ClosedByNoteOff"] == 1 and r.active == 0


def test_notes_on_other_channels_are_not_closed_by_cc123_of_another_channel():
    r = sim_check.check_stream(["SIM tx 91 3c 64", "SIM tx b0 7b 00"])
    assert r.active == 1 and r.stuck == ["ch1/60"]


def test_lines_that_are_not_midi_are_ignored():
    r = sim_check.check_stream(["I (1) boot: SIM tx is just text", "SIM tx zz zz zz", ""])
    assert r.stats["NoteOn"] == 0


# ---- command line ---------------------------------------------------------------------------------


def test_cli_passes_and_fails_with_the_right_exit_code(tmp_path, capsys):
    ok = tmp_path / "ok.log"
    ok.write_text("\n".join(good_log()), encoding="utf-8")
    assert sim_check.main([str(ok)]) == 0
    assert "PASS" in capsys.readouterr().out

    bad = tmp_path / "bad.log"
    bad.write_text("\n".join([*good_log(), "E (1) x: boom"]), encoding="utf-8")
    assert sim_check.main([str(bad)]) == 1
    assert "FAIL" in capsys.readouterr().out
