"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const proto = require("./protocol.js");

test("parseFrame parses 14-field live snapshot with jingle and repeat", () => {
  const frame = proto.parseFrame("~V1 0 2 1 1 64 64 67 71 76 79 83 0 1");
  assert.deepEqual(frame, {
    status: "live",
    mode: 0,
    chord: 2,
    shift: 1,
    minor: 1,
    pitch: 64,
    notes: [64, 67, 71, 76, 79, 83],
    jingle: 0,
    repeat: 1,
  });
});

test("parseFrame stays backward-compatible with legacy 12-field frames", () => {
  const frame = proto.parseFrame("~V1 1 0 0 0 60 60 64 67 -1 -1 -1");
  assert.deepEqual(frame, {
    status: "live",
    mode: 1,
    chord: 0,
    shift: 0,
    minor: 0,
    pitch: 60,
    notes: [60, 64, 67, -1, -1, -1],
    jingle: -1,
    repeat: 0,
  });
});

test("parseFrame rejects malformed or out-of-range frames", () => {
  assert.equal(proto.parseFrame(""), null);
  assert.equal(proto.parseFrame("~M 90 3C 64"), null);
  assert.equal(proto.parseFrame("~V1 3 0 0 0 60 60 64 67 -1 -1 -1 -1 0"), null);
  assert.equal(proto.parseFrame("~V1 1 7 0 0 60 60 64 67 -1 -1 -1 -1 0"), null);
  assert.equal(proto.parseFrame("~V1 1 0 2 0 60 60 64 67 -1 -1 -1 -1 0"), null);
  assert.equal(proto.parseFrame("~V1 1 0 0 0 128 60 64 67 -1 -1 -1 -1 0"), null);
  assert.equal(proto.parseFrame("~V1 1 0 0 0 60 60 64 67 -1 -1 -1 0 2"), null);
  assert.equal(proto.parseFrame(null), null);
});

test("formatJingleCommand encodes valid wire commands and rejects invalid ones", () => {
  assert.equal(proto.formatJingleCommand("play", 0, false), "~J 0 0\n");
  assert.equal(proto.formatJingleCommand("play", 0, true), "~J 0 1\n");
  assert.equal(proto.formatJingleCommand("play", 1, false), "~J 1 0\n");
  assert.equal(proto.formatJingleCommand("play", 2, true), "~J 2 1\n");
  assert.equal(proto.formatJingleCommand("stop", -1, true), "~J -1 1\n");
  assert.equal(proto.formatJingleCommand("repeat", 0, true), "~R 1\n");
  assert.equal(proto.formatJingleCommand("repeat", 0, false), "~R 0\n");
  assert.equal(proto.formatJingleCommand("play", 3, false), null);
  assert.equal(proto.formatJingleCommand("play", -1, false), null);
  assert.equal(proto.formatJingleCommand("unknown", 0, false), null);
});

test("createLineAssembler reassembles MTU-20 BLE notification chunks safely", () => {
  const received = [];
  const asm = proto.createLineAssembler(line => received.push(line));
  asm.push("~V1 1 0 0 0 60 60 64");
  asm.push(" 67 -1 -1 -1 -1 0\n");
  assert.equal(received.length, 1);
  const parsed = proto.parseFrame(received[0]);
  assert.equal(parsed.chord, 0);
  assert.deepEqual(parsed.notes, [60, 64, 67, -1, -1, -1]);

  // Oversized unterminated noise is dropped instead of growing without bound.
  asm.push("x".repeat(300));
  asm.push("~V1 2 4 0 0 67 67 -1 -1 -1 -1 -1 -1 0\r\n");
  assert.equal(received.length, 2);
  assert.equal(proto.parseFrame(received[1]).mode, 2);

  asm.reset();
});

test("midiToFreqHz computes accurate 12-TET frequencies and rejects out-of-range notes", () => {
  assert.ok(Math.abs(proto.midiToFreqHz(69) - 440) < 1e-6);
  assert.ok(Math.abs(proto.midiToFreqHz(60) - 261.625565) < 1e-4);
  assert.ok(Math.abs(proto.midiToFreqHz(72) - 523.251131) < 1e-4);
  assert.equal(proto.midiToFreqHz(-1), 0);
  assert.equal(proto.midiToFreqHz(128), 0);
  assert.equal(proto.midiToFreqHz(NaN), 0);
});

test("buildChordNotes emits strictly 3 notes in Chord mode, 1 in Note mode, and 6 in Strum mode", () => {
  assert.deepEqual(proto.buildChordNotes(0, false, 0, 1), [60, 64, 67, -1, -1, -1]);
  assert.deepEqual(proto.buildChordNotes(0, true, 0, 1), [60, 63, 67, -1, -1, -1]);
  assert.deepEqual(proto.buildChordNotes(0, false, 1, 1), [61, 65, 68, -1, -1, -1]);
  assert.deepEqual(proto.buildChordNotes(0, false, -1, 2), [59, -1, -1, -1, -1, -1]);
  assert.deepEqual(proto.buildChordNotes(0, false, 0, 0), [60, 64, 67, 72, 76, 79]);
  assert.deepEqual(proto.buildChordNotes(-1, false, 0, 1), [-1, -1, -1, -1, -1, -1]);
});

test("describePhysicalGesture maps chord, mode, and joystick variation for accessible coaching", () => {
  const idle = proto.describePhysicalGesture({ mode: 1, chord: -1, shift: 0, minor: 0 });
  assert.equal(idle.keyNumber, 0);
  assert.equal(idle.joystickDir, "center");

  const cMinor = proto.describePhysicalGesture({ mode: 1, chord: 0, shift: 0, minor: 1 });
  assert.equal(cMinor.keyNumber, 1);
  assert.equal(cMinor.joystickDir, "down");
  assert.match(cMinor.summary, /Tecla 1/);
  assert.match(cMinor.summary, /baixo/);

  const fSharp = proto.describePhysicalGesture({ mode: 1, chord: 3, shift: 1, minor: 0 });
  assert.equal(fSharp.keyNumber, 4);
  assert.equal(fSharp.joystickDir, "left");

  const bFlat = proto.describePhysicalGesture({ mode: 2, chord: 6, shift: -1, minor: 0 });
  assert.equal(bFlat.keyNumber, 7);
  assert.equal(bFlat.joystickDir, "right");

  const strum = proto.describePhysicalGesture({ mode: 0, chord: 4, shift: 0, minor: 0 });
  assert.equal(strum.keyNumber, 5);
  assert.match(strum.summary, /palhetar/);
});

test("buildSpeechAnnouncement spells accidentals in natural Portuguese", () => {
  const text = proto.buildSpeechAnnouncement(
    { mode: 1, chord: 0, shift: 1, minor: 0 },
    "Dó♯ maior",
    "Dó♯4 · Mi♯4 · Sol♯4",
  );
  assert.match(text, /Dó sustenido maior/);
  assert.match(text, /modo Acorde/);
  assert.match(text, /Tecla 1/);
  assert.equal(proto.buildSpeechAnnouncement({ mode: 1, chord: -1 }, "—", "—"), "");
});

test("evalJingleFrame evaluates all 3 Christmas jingles accurately", () => {
  // Song 0: Noite Feliz (Note mode, 1 voice)
  assert.ok(proto.getJingleDurationMs(0) > 15000);
  const f0 = proto.evalJingleFrame(0, 10);
  assert.equal(f0.mode, 2);
  assert.equal(f0.chord, 4); // G
  assert.deepEqual(f0.notes, [67, -1, -1, -1, -1, -1]);

  // Song 1: All I Want for Christmas Is You (Chord mode, G major 3-note simultaneous triad)
  const f1 = proto.evalJingleFrame(1, 10);
  assert.equal(f1.mode, 1);
  assert.equal(f1.chord, 4); // G major
  assert.deepEqual(f1.notes, [67, 71, 74, -1, -1, -1]);
  assert.ok(f1.velocity > 0 && f1.velocity <= 127);

  // Song 2: Last Christmas (Strum mode, 108 BPM, 2 bars/chord: C -> Am -> Dm -> G)
  const f2Start = proto.evalJingleFrame(2, 5);
  assert.equal(f2Start.mode, 0);
  assert.equal(f2Start.chord, 0); // C major
  assert.deepEqual(f2Start.notes, [60, -1, -1, -1, -1, -1]);
  const f2Full = proto.evalJingleFrame(2, 200);
  assert.deepEqual(f2Full.notes, [60, 64, 67, 72, 76, 79]);
  const f2Am = proto.evalJingleFrame(2, 4600);
  assert.equal(f2Am.chord, 5); // A minor (starts at bar 3 = 16 * 278 = 4448 ms)
  assert.equal(f2Am.minor, 1);

  // Past end or invalid song returns null
  assert.equal(proto.evalJingleFrame(1, proto.getJingleDurationMs(1) + 10), null);
  assert.equal(proto.evalJingleFrame(9, 0), null);
});
