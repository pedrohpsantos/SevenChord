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
