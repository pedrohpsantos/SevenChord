"use strict";

(function initProtocol(globalScope) {
  const BLE_MIDI_SERVICE_UUID = "03b80e5a-ede8-4b33-a751-6ce34ec4c700";
  const BLE_VIEW_SERVICE_UUID = "7c0d0001-3800-4f53-8e00-736576656e63";
  const BLE_VIEW_STATE_UUID = "7c0d0002-3800-4f53-8e00-736576656e63";
  const BLE_VIEW_CMD_UUID = "7c0d0003-3800-4f53-8e00-736576656e63";
  const MAX_JINGLE_SONGS = 3;
  const MAX_TAIL_LEN = 256;

  const CHORD_OFFSETS = [0, 2, 4, 5, 7, 9, 11];
  const CHORD_NAMES_PT = ["Dó", "Ré", "Mi", "Fá", "Sol", "Lá", "Si"];
  const CHORD_LETTERS = ["C", "D", "E", "F", "G", "A", "B"];
  const MODE_NAMES_PT = ["Palhetada", "Acorde", "Nota"];

  // Exact song scores mirrored from components/sevenchord_core/sc_jingle.c.
  const JINGLE_CATALOG = [
    {
      id: 0,
      name: "Noite Feliz",
      mode: 2,
      unitMs: 175,
      restMs: 15,
      // [key (0..6 base, +7 upper octave), beats]
      steps: [
        [4, 3], [5, 1], [4, 2], [2, 6],
        [4, 3], [5, 1], [4, 2], [2, 6],
        [8, 4], [8, 2], [6, 6],
        [7, 4], [7, 2], [4, 6],
        [5, 4], [5, 2], [7, 3], [6, 1], [5, 2],
        [4, 3], [5, 1], [4, 2], [2, 6],
        [5, 4], [5, 2], [7, 3], [6, 1], [5, 2],
        [4, 3], [5, 1], [4, 2], [2, 6],
        [8, 4], [8, 2], [10, 3], [8, 1], [6, 2],
        [7, 6], [9, 6],
        [7, 2], [4, 2], [2, 2], [4, 3], [3, 1], [1, 2], [0, 12],
      ],
    },
    {
      id: 1,
      name: "All I Want for Christmas Is You",
      mode: 1,
      unitMs: 220,
      restMs: 10,
      // [chord (0..6), minor (0|1), beats, velocity]
      steps: [
        [4, 0, 4, 102], [4, 0, 2, 82], [4, 0, 2, 92],
        [2, 1, 4, 98], [2, 1, 2, 80], [2, 1, 2, 90],
        [0, 0, 4, 104], [0, 0, 4, 88],
        [0, 1, 4, 102], [0, 1, 4, 86],
        [4, 0, 3, 104], [4, 0, 1, 82],
        [6, 0, 3, 100], [6, 0, 1, 82],
        [2, 1, 3, 98], [2, 1, 1, 82],
        [0, 1, 4, 102],
        [4, 0, 3, 104], [2, 0, 3, 98], [5, 1, 3, 96], [1, 0, 3, 104],
        [4, 0, 2, 106], [2, 1, 2, 96], [0, 0, 2, 102], [1, 0, 2, 106],
        [4, 0, 2, 100], [2, 1, 2, 94], [0, 0, 2, 102], [1, 0, 2, 108],
        [4, 0, 8, 112],
      ],
    },
    {
      id: 2,
      name: "Last Christmas",
      mode: 0,
      unitMs: 250,
      restMs: 10,
      cascadeMs: 32,
      // [chord (0..6), minor (0|1), up (0=down 0->5, 1=up 5->0), beats, velocity]
      steps: [
        [0, 0, 0, 2, 108], [0, 0, 0, 2, 94], [0, 0, 1, 1, 78], [0, 0, 0, 1, 92], [0, 0, 1, 2, 82],
        [5, 1, 0, 2, 106], [5, 1, 0, 2, 92], [5, 1, 1, 1, 76], [5, 1, 0, 1, 90], [5, 1, 1, 2, 80],
        [1, 1, 0, 2, 106], [1, 1, 0, 2, 92], [1, 1, 1, 1, 76], [1, 1, 0, 1, 90], [1, 1, 1, 2, 80],
        [4, 0, 0, 2, 108], [4, 0, 0, 2, 96], [4, 0, 1, 1, 80], [4, 0, 0, 1, 94], [4, 0, 1, 2, 84],
        [0, 0, 0, 2, 110], [0, 0, 0, 2, 96], [0, 0, 1, 1, 80], [0, 0, 0, 1, 94], [0, 0, 1, 2, 84],
        [5, 1, 0, 2, 108], [5, 1, 0, 2, 94], [5, 1, 1, 1, 78], [5, 1, 0, 1, 92], [5, 1, 1, 2, 82],
        [1, 1, 0, 2, 108], [1, 1, 0, 2, 94], [1, 1, 1, 1, 78], [1, 1, 0, 1, 92], [1, 1, 1, 2, 82],
        [4, 0, 0, 2, 110], [4, 0, 0, 2, 98], [4, 0, 1, 2, 86], [4, 0, 0, 2, 102],
        [0, 0, 0, 6, 112],
      ],
    },
  ];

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

  function midiToFreqHz(note) {
    if (typeof note !== "number" || !Number.isFinite(note) || note < 0 || note > 127) {
      return 0;
    }
    return 440 * Math.pow(2, (note - 69) / 12);
  }

  function buildChordNotes(chord, minor, shift, mode) {
    if (!Number.isInteger(chord) || chord < 0 || chord > 6) {
      return [-1, -1, -1, -1, -1, -1];
    }
    const clampedShift = shift < 0 ? -1 : shift > 0 ? 1 : 0;
    const root = 60 + CHORD_OFFSETS[chord] + clampedShift;
    const third = minor ? 3 : 4;
    if (mode === 2) {
      return [root, -1, -1, -1, -1, -1];
    }
    if (mode === 0) {
      return [root, root + third, root + 7, root + 12, root + third + 12, root + 19];
    }
    return [root, root + third, root + 7, -1, -1, -1];
  }

  function stepBeats(song, step) {
    if (song.mode === 2) return step[1];
    if (song.mode === 1) return step[2];
    return step[3];
  }

  function getJingleDurationMs(songId) {
    const song = JINGLE_CATALOG[songId];
    if (!song) return 0;
    let total = 0;
    for (const step of song.steps) {
      total += stepBeats(song, step) * song.unitMs;
    }
    return total;
  }

  function evalJingleFrame(songId, elapsedMs) {
    const song = JINGLE_CATALOG[songId];
    if (!song || typeof elapsedMs !== "number" || elapsedMs < 0) return null;

    let remaining = elapsedMs;
    const totalMs = getJingleDurationMs(songId);
    for (let i = 0; i < song.steps.length; i++) {
      const step = song.steps[i];
      const beats = stepBeats(song, step);
      const dur = beats * song.unitMs;
      if (remaining < dur) {
        const progress = totalMs > 0 ? Math.min(1, elapsedMs / totalMs) : 0;
        const inRest = remaining >= dur - song.restMs;

        if (song.mode === 2) {
          const key = step[0];
          const deg = key % 7;
          const oct = Math.floor(key / 7);
          const root = 60 + CHORD_OFFSETS[deg] + 12 * oct;
          return {
            stepId: i + 1,
            mode: 2,
            chord: deg,
            minor: 0,
            shift: 0,
            up: false,
            velocity: 100,
            notes: inRest ? [-1, -1, -1, -1, -1, -1] : [root, -1, -1, -1, -1, -1],
            progress,
          };
        }

        if (song.mode === 1) {
          const [chord, minor, , velocity = 100] = step;
          return {
            stepId: i + 1,
            mode: 1,
            chord,
            minor,
            shift: 0,
            up: false,
            velocity,
            notes: inRest ? [-1, -1, -1, -1, -1, -1] : buildChordNotes(chord, Boolean(minor), 0, 1),
            progress,
          };
        }

        const [chord, minor, up, , velocity = 100] = step;
        const full = buildChordNotes(chord, Boolean(minor), 0, 0);
        const notes = [-1, -1, -1, -1, -1, -1];
        if (!inRest) {
          for (let s = 0; s < 6; s++) {
            const order = up ? (5 - s) : s;
            if (remaining >= order * song.cascadeMs) {
              notes[s] = full[s];
            }
          }
        }
        return {
          stepId: i + 1,
          mode: 0,
          chord,
          minor,
          shift: 0,
          up: Boolean(up),
          velocity,
          notes,
          progress,
        };
      }
      remaining -= dur;
    }
    return null;
  }

  function describePhysicalGesture(state) {
    const mode = state && typeof state.mode === "number" && state.mode >= 0 && state.mode <= 2 ? state.mode : 1;
    const modeName = MODE_NAMES_PT[mode];
    const chord = state && typeof state.chord === "number" && state.chord >= 0 && state.chord <= 6 ? state.chord : -1;
    const shift = state && typeof state.shift === "number" ? state.shift : 0;
    const minor = Boolean(state && state.minor);

    if (chord < 0) {
      return {
        keyNumber: 0,
        keyLabel: "Nenhuma tecla",
        joystickDir: "center",
        joystickSymbol: "●",
        joystickLabel: "Joystick no centro",
        modeName,
        summary: "Pressione uma das 7 teclas (1 Dó a 7 Si) na placa ou na bancada abaixo.",
      };
    }

    const keyNumber = chord + 1;
    const keyLabel = `Tecla ${keyNumber} · ${CHORD_NAMES_PT[chord]} (${CHORD_LETTERS[chord]})`;

    let joystickDir = "center";
    let joystickSymbol = "●";
    let joystickLabel = mode === 2 ? "Centro (nota natural)" : mode === 0 ? "Mova ↑ ↓ para palhetar" : "Centro ou ↑ (maior)";

    if (shift > 0) {
      joystickDir = "left";
      joystickSymbol = "←";
      joystickLabel = "Esquerda (sustenido ♯)";
    } else if (shift < 0) {
      joystickDir = "right";
      joystickSymbol = "→";
      joystickLabel = "Direita (bemol ♭)";
    } else if (minor && mode !== 2) {
      joystickDir = "down";
      joystickSymbol = "↓";
      joystickLabel = "Baixo (acorde menor)";
    } else if (mode === 1) {
      joystickDir = "up";
      joystickSymbol = "↑";
      joystickLabel = "Centro ou cima (maior)";
    }

    let summary;
    if (mode === 0) {
      summary = `Segure a ${keyLabel} e mova o joystick para cima e para baixo para palhetar as 6 cordas${minor ? " (menor)" : ""}.`;
    } else if (shift > 0) {
      summary = `Segure a ${keyLabel} com o joystick para a esquerda (sustenido).`;
    } else if (shift < 0) {
      summary = `Segure a ${keyLabel} com o joystick para a direita (bemol).`;
    } else if (minor && mode !== 2) {
      summary = `Segure a ${keyLabel} com o joystick para baixo (menor).`;
    } else if (mode === 2) {
      summary = `Segure a ${keyLabel} no modo Nota (1 voz pura).`;
    } else {
      summary = `Segure a ${keyLabel} para soar a tríade maior simultânea (3 notas).`;
    }

    return {
      keyNumber,
      keyLabel,
      joystickDir,
      joystickSymbol,
      joystickLabel,
      modeName,
      summary,
    };
  }

  function spellForSpeech(text) {
    return String(text || "")
      .replace(/♯♯/g, " dobrado sustenido")
      .replace(/♭♭/g, " dobrado bemol")
      .replace(/♯/g, " sustenido")
      .replace(/♭/g, " bemol")
      .replace(/·/g, ",");
  }

  function buildSpeechAnnouncement(state, chordText, notesText) {
    if (!state || state.chord < 0) {
      return "";
    }
    const gesture = describePhysicalGesture(state);
    const spokenChord = spellForSpeech(chordText);
    const spokenNotes = notesText && notesText !== "—" ? spellForSpeech(notesText) : "";
    const notesPart = spokenNotes ? `: ${spokenNotes}.` : ".";
    return `${spokenChord}, modo ${gesture.modeName}${notesPart} ${gesture.keyLabel}.`;
  }

  const api = {
    BLE_MIDI_SERVICE_UUID,
    BLE_VIEW_SERVICE_UUID,
    BLE_VIEW_STATE_UUID,
    BLE_VIEW_CMD_UUID,
    JINGLE_CATALOG,
    parseFrame,
    formatJingleCommand,
    createLineAssembler,
    midiToFreqHz,
    buildChordNotes,
    getJingleDurationMs,
    evalJingleFrame,
    describePhysicalGesture,
    buildSpeechAnnouncement,
  };

  if (typeof module !== "undefined" && module.exports) {
    module.exports = api;
  }
  if (globalScope) {
    globalScope.SevenChordProtocol = api;
  }
})(typeof globalThis !== "undefined" ? globalThis : this);
