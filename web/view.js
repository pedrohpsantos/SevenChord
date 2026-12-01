"use strict";
const el = id => document.getElementById(id);
const sharp = ["Dó", "Dó♯", "Ré", "Ré♯", "Mi", "Fá", "Fá♯", "Sol", "Sol♯", "Lá", "Lá♯", "Si"];
const flat = ["Dó", "Ré♭", "Ré", "Mi♭", "Mi", "Fá", "Sol♭", "Sol", "Lá♭", "Lá", "Si♭", "Si"];
const roots = ["Dó", "Ré", "Mi", "Fá", "Sol", "Lá", "Si"];
const letters = ["C", "D", "E", "F", "G", "A", "B"];
const modes = ["Palhetada", "Acorde", "Nota"];
const jingleNames = ["Noite Feliz"];
const keys = new Map();
const degrees = ["Fundamental", "Terça", "Quinta"];
const offsets = [0, 2, 4, 5, 7, 9, 11];
const accidentals = ["♭♭", "♭", "", "♯", "♯♯"];
const degreeCells = [];
const guitarRows = [];
const black = new Set([1, 3, 6, 8, 10]);
const pitches = Array.from({ length: 38 }, (_, i) => i + 55);
const whites = pitches.filter(n => !black.has(n % 12)).length;

let whiteCount = 0;
for (const n of pitches) {
  const key = document.createElement("span");
  key.className = "key";
  if (black.has(n % 12)) {
    key.classList.add("black");
    key.style.left = (100 * whiteCount / whites) + "%";
    key.style.width = (62 / whites) + "%";
  } else {
    whiteCount++;
    if (n % 12 === 0) key.textContent = "Dó" + (Math.floor(n / 12) - 1);
  }
  keys.set(n, key);
  el("keys").append(key);
}

const stringMeta = [
  { label: "6ª corda", sub: "Grave", gauge: "3.6px", treble: false },
  { label: "5ª corda", sub: "Terça", gauge: "3.1px", treble: false },
  { label: "4ª corda", sub: "Quinta", gauge: "2.6px", treble: false },
  { label: "3ª corda", sub: "Oitava", gauge: "2.2px", treble: true },
  { label: "2ª corda", sub: "Aguda", gauge: "1.8px", treble: true },
  { label: "1ª corda", sub: "Mais aguda", gauge: "1.4px", treble: true },
];

stringMeta.forEach(meta => {
  const li = document.createElement("li");
  li.className = meta.treble ? "g-string treble" : "g-string";
  const label = document.createElement("span");
  label.className = "g-label";
  label.textContent = meta.label;
  const small = document.createElement("small");
  small.textContent = meta.sub;
  label.append(small);
  const wire = document.createElement("span");
  wire.className = "g-wire";
  wire.style.setProperty("--gauge", meta.gauge);
  const noteBadge = document.createElement("span");
  noteBadge.className = "g-note";
  noteBadge.textContent = "—";
  li.append(label, wire, noteBadge);
  el("guitar-strings").append(li);
  guitarRows.push({ li, wire, noteBadge });
});

for (const degree of degrees) {
  const cell = document.createElement("li");
  const index = document.createElement("span");
  index.textContent = degree;
  const note = document.createElement("b");
  cell.append(index, note);
  el("strings").append(cell);
  degreeCells.push(note);
}

let previewGuitar = false;
let lastLiveState = null;
let currentJingle = -1;
let serialPort = null;

function setInstrumentView(showGuitar, live) {
  el("keys-wrap").hidden = showGuitar;
  el("legend-keys").hidden = showGuitar;
  el("guitar-wrap").hidden = !showGuitar;
  el("legend-guitar").hidden = !showGuitar;
  el("panel-title").textContent = showGuitar ? "Violão · 6 cordas (Palhetada)" : "Notas ativas";
  const previewBtn = el("preview-toggle");
  previewBtn.hidden = live;
  previewBtn.textContent = showGuitar ? "Prévia: Teclado" : "Prévia: Violão";
}

function draw(state) {
  const live = state.status === "live";
  lastLiveState = live ? state : null;
  const active = new Set(live ? state.notes.filter(n => n >= 0) : []);
  const accidental = state.shift < 0 ? "♭" : state.shift > 0 ? "♯" : "";
  const selected = live && state.chord >= 0;
  const single = live && state.mode === 2;
  const strum = live && state.mode === 0;
  const reference = selected ? 60 + offsets[state.chord] + state.shift : -1;
  const firstVoice = live ? state.notes.findIndex(n => n >= 0) : -1;
  const root = selected && firstVoice >= 0 ? state.notes[firstVoice] -
    [0, state.minor ? 3 : 4, 7][firstVoice % 3] - 12 * Math.floor(firstVoice / 3) : reference;
  const intervals = [0, state.minor ? 3 : 4, 7];

  function note(n) {
    if (n < 0) return "—";
    const degree = intervals.findIndex(delta => ((n - root - delta) % 12 + 12) % 12 === 0);
    if (selected && degree >= 0) {
      // A third above C is spelled E, even when its pitch is E-flat.
      const index = state.chord + 2 * degree;
      const letter = index % 7;
      const natural = 60 + offsets[letter] + 12 * Math.floor(index / 7);
      const alteration = reference + intervals[degree] - natural;
      return roots[letter] + accidentals[alteration + 2] + (Math.floor((n - alteration) / 12) - 1);
    }
    const names = state.shift < 0 ? flat : sharp;
    return names[n % 12] + (Math.floor(n / 12) - 1);
  }

  el("status").textContent = live ? "Instrumento conectado" :
    state.status === "offline" ? "USB desconectado ou ocupado" : "Aguardando instrumento";
  el("status").classList.toggle("live", live);
  el("choice").textContent = single ? "Nota selecionada" : "Acorde selecionado";
  el("chord").textContent = selected ? letters[state.chord] + accidental + (state.minor && !single ? "m" : "") : "—";
  el("name").textContent = selected ?
    roots[state.chord] + accidental + (single ? "" : state.minor ? " menor" : " maior") :
    live ? "Toque uma tecla" : "Aguardando a placa";
  const sounding = [...active].map(note).join(" · ") || "—";
  el("pitch").textContent = sounding;
  el("mode").textContent = "Modo · " + (live ? modes[state.mode] : "—");
  el("notes").textContent = active.size === 1 ? "1 voz" : active.size + " vozes";

  const showGuitar = live ? strum : previewGuitar;
  setInstrumentView(showGuitar, live);

  for (const [n, key] of keys) {
    const isActive = active.has(n);
    const isSounding = live && state.pitch >= 0 && n === state.pitch;
    key.classList.toggle("active", isActive);
    key.classList.toggle("sounding", isSounding);
  }

  guitarRows.forEach((row, i) => {
    const activeNote = live ? state.notes[i] : -1;
    const expectedNote = selected ? reference + intervals[i % 3] + 12 * Math.floor(i / 3) : -1;
    const shownNote = activeNote >= 0 ? activeNote : expectedNote;
    const wasActive = row.li.classList.contains("active");
    const isNowActive = activeNote >= 0;
    row.noteBadge.textContent = shownNote >= 0 ? note(shownNote) : "—";
    row.li.classList.toggle("active", isNowActive);
    if (isNowActive && !wasActive) {
      row.wire.style.animation = "none";
      void row.wire.offsetWidth;
      row.wire.style.animation = "";
    }
  });

  el("composition").textContent = single ? "Nota selecionada" : "Notas da tríade";
  degreeCells.forEach((cell, i) => {
    const n = selected ? root + intervals[i] : -1;
    cell.parentElement.hidden = single && i > 0;
    cell.textContent = active.size ? note(n) : note(n).replace(/-?\d+$/, "");
    cell.parentElement.classList.toggle("on", active.has(n) || active.has(n + 12));
  });

  // Sync jingle controls from live device telemetry.
  const jingleId = live && typeof state.jingle === "number" ? state.jingle : -1;
  const repeatOn = live && Boolean(state.repeat);
  currentJingle = jingleId;
  const canControl = live && (isLocalBridge || Boolean(serialPort && serialPort.writable));
  el("jingle-select").disabled = !canControl;
  el("jingle-play").disabled = !canControl;
  el("jingle-repeat").disabled = !canControl;

  if (jingleId >= 0) {
    el("jingle-play").textContent = "Parar jingle";
    el("jingle-play").classList.add("playing");
    const title = jingleNames[jingleId] || "Jingle";
    el("jingle-state").textContent = repeatOn ? `Tocando ${title} (repetição ativa)` : `Tocando ${title}`;
  } else {
    el("jingle-play").textContent = "Tocar jingle";
    el("jingle-play").classList.remove("playing");
    el("jingle-state").textContent = canControl ?
      (repeatOn ? "Pronto · repetição em loop ativada" : "Pronto para tocar Noite Feliz na placa") :
      "Conecte via USB para tocar ou repetir na placa";
  }
  if (live) {
    el("jingle-repeat").checked = repeatOn;
  }
}

// A public HTTPS page reads and writes the user's port locally. The Python server explicitly
// identifies itself in the HTML and supplies the local HTTP/SSE USB bridge.
const isLocalBridge = document.documentElement.hasAttribute("data-local-bridge");

function parseUsbLine(line) {
  const fields = line.trim().split(/\s+/);
  if ((fields.length !== 12 && fields.length !== 14) || fields.shift() !== "~V1" ||
      !fields.every(f => /^-?\d{1,3}$/.test(f))) return null;
  const nums = fields.map(Number);
  const [mode, chord, shift, minor, pitch] = nums;
  const notes = nums.slice(5, 11);
  const jingle = nums.length === 13 ? nums[11] : -1;
  const repeat = nums.length === 13 ? nums[12] : 0;
  if (mode < 0 || mode > 2 || chord < -1 || chord > 6 || Math.abs(shift) > 1 ||
      minor < 0 || minor > 1 || ![pitch, ...notes].every(n => n >= -1 && n <= 127) ||
      jingle < -1 || jingle > 8 || (repeat !== 0 && repeat !== 1)) return null;
  return { status: "live", mode, chord, shift, minor, pitch, notes, jingle, repeat };
}

async function sendJingleCommand(action, song, repeat) {
  if (isLocalBridge) {
    const res = await fetch("/jingle", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action, song, repeat }),
    });
    if (!res.ok) {
      el("jingle-state").textContent = "Não foi possível enviar o comando pela ponte USB.";
    }
    return;
  }
  if (!serialPort || !serialPort.writable) {
    return;
  }
  let wire = "";
  const rep = repeat ? 1 : 0;
  if (action === "play") {
    wire = `~J ${song} ${rep}\n`;
  } else if (action === "stop") {
    wire = `~J -1 ${rep}\n`;
  } else if (action === "repeat") {
    wire = `~R ${rep}\n`;
  } else {
    return;
  }
  const writer = serialPort.writable.getWriter();
  try {
    await writer.write(new TextEncoder().encode(wire));
  } finally {
    writer.releaseLock();
  }
}

el("preview-toggle").addEventListener("click", () => {
  previewGuitar = !previewGuitar;
  if (!lastLiveState) {
    setInstrumentView(previewGuitar, false);
  }
});

el("jingle-play").addEventListener("click", async () => {
  const song = Number(el("jingle-select").value) || 0;
  const repeat = el("jingle-repeat").checked;
  try {
    if (currentJingle >= 0) {
      await sendJingleCommand("stop", -1, repeat);
    } else {
      await sendJingleCommand("play", song, repeat);
    }
  } catch {
    el("jingle-state").textContent = "Falha ao comunicar com a porta USB.";
  }
});

el("jingle-repeat").addEventListener("change", async () => {
  const repeat = el("jingle-repeat").checked;
  try {
    await sendJingleCommand("repeat", 0, repeat);
  } catch {
    el("jingle-state").textContent = "Falha ao atualizar a repetição na porta USB.";
  }
});

function startBrowserUsb() {
  const button = el("connect");
  if (!navigator.serial) {
    el("status").textContent = "Para usar USB, abra no Chrome ou Edge no computador.";
    return;
  }
  button.hidden = false;
  let reader = null;
  button.onclick = async () => {
    button.disabled = true;
    if (reader) {
      try { await reader.cancel(); } catch { /* USB may already be unplugged. */ }
      return;
    }
    let port, timer, opened = false;
    let message = "USB desconectado";
    try {
      port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x10c4, usbProductId: 0xea60 }] });
      await port.open({ baudRate: 115200 });
      opened = true;
      serialPort = port;
      await port.setSignals({ dataTerminalReady: false, requestToSend: false });
      reader = port.readable.getReader();
      button.textContent = "Desconectar";
      button.disabled = false;
      draw({ status: "waiting" });
      const decoder = new TextDecoder();
      let tail = "", last = Date.now();
      timer = setInterval(() => {
        if (Date.now() - last > 2000) draw({ status: "waiting" });
      }, 500);
      for (;;) {
        const { value, done } = await reader.read();
        if (done) break;
        const lines = (tail + decoder.decode(value, { stream: true })).split("\n");
        tail = lines.pop();
        if (tail.length > 256) tail = "";
        for (const line of lines) {
          const state = parseUsbLine(line);
          if (state) {
            last = Date.now();
            draw(state);
          }
        }
      }
    } catch (error) {
      message = error.name === "NotFoundError" ? "Nenhuma porta selecionada" :
        "USB indisponível. Feche outros visores desta placa e reconecte.";
    } finally {
      clearInterval(timer);
      if (reader) reader.releaseLock();
      reader = null;
      serialPort = null;
      if (opened) {
        try { await port.close(); } catch { /* A removed device is already closed. */ }
      }
      draw({ status: "offline" });
      el("status").textContent = message;
      button.textContent = "Conectar USB";
      button.disabled = false;
    }
  };
}

draw({ status: "waiting" });
if (isLocalBridge) {
  const events = new EventSource("/events");
  events.onmessage = event => draw(JSON.parse(event.data));
  events.onerror = () => draw({ status: "offline" });
} else {
  startBrowserUsb();
}
