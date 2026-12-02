"use strict";

(function initProtocol(globalScope) {
  const BLE_MIDI_SERVICE_UUID = "03b80e5a-ede8-4b33-a751-6ce34ec4c700";
  const BLE_VIEW_SERVICE_UUID = "7c0d0001-3800-4f53-8e00-736576656e63";
  const BLE_VIEW_STATE_UUID = "7c0d0002-3800-4f53-8e00-736576656e63";
  const BLE_VIEW_CMD_UUID = "7c0d0003-3800-4f53-8e00-736576656e63";
  const MAX_JINGLE_SONGS = 1;
  const MAX_TAIL_LEN = 256;

  function parseFrame(line) {
    if (typeof line !== "string") return null;
    const trimmed = line.trim();
    if (!trimmed) return null;
    const fields = trimmed.split(/\s+/);
    if ((fields.length !== 12 && fields.length !== 14) || fields.shift() !== "~V1" ||
        !fields.every(f => /^-?\d{1,3}$/.test(f))) {
      return null;
    }
    const nums = fields.map(Number);
    const [mode, chord, shift, minor, pitch] = nums;
    const notes = nums.slice(5, 11);
    const jingle = nums.length === 13 ? nums[11] : -1;
    const repeat = nums.length === 13 ? nums[12] : 0;
    if (mode < 0 || mode > 2 || chord < -1 || chord > 6 || Math.abs(shift) > 1 ||
        minor < 0 || minor > 1 || ![pitch, ...notes].every(n => n >= -1 && n <= 127) ||
        jingle < -1 || jingle > 8 || (repeat !== 0 && repeat !== 1)) {
      return null;
    }
    return { status: "live", mode, chord, shift, minor, pitch, notes, jingle, repeat };
  }

  function formatJingleCommand(action, song, repeat) {
    const rep = repeat ? 1 : 0;
    if (action === "play") {
      if (!Number.isInteger(song) || song < 0 || song >= MAX_JINGLE_SONGS) return null;
      return `~J ${song} ${rep}\n`;
    }
    if (action === "stop") {
      return `~J -1 ${rep}\n`;
    }
    if (action === "repeat") {
      return `~R ${rep}\n`;
    }
    return null;
  }

  function createLineAssembler(onLine) {
    let tail = "";
    return {
      push(chunk) {
        if (typeof chunk !== "string" || !chunk) return;
        const lines = (tail + chunk).split(/\r?\n/);
        tail = lines.pop() || "";
        if (tail.length > MAX_TAIL_LEN) {
          tail = "";
        }
        for (const line of lines) {
          if (line.length > 0) {
            onLine(line);
          }
        }
      },
      reset() {
        tail = "";
      },
    };
  }

  const api = {
    BLE_MIDI_SERVICE_UUID,
    BLE_VIEW_SERVICE_UUID,
    BLE_VIEW_STATE_UUID,
    BLE_VIEW_CMD_UUID,
    parseFrame,
    formatJingleCommand,
    createLineAssembler,
  };

  if (typeof module !== "undefined" && module.exports) {
    module.exports = api;
  }
  if (globalScope) {
    globalScope.SevenChordProtocol = api;
  }
})(typeof globalThis !== "undefined" ? globalThis : this);
