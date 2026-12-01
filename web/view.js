"use strict";
const el = id => document.getElementById(id);
const sharp = ["Dó","Dó♯","Ré","Ré♯","Mi","Fá","Fá♯","Sol","Sol♯","Lá","Lá♯","Si"];
const flat = ["Dó","Ré♭","Ré","Mi♭","Mi","Fá","Sol♭","Sol","Lá♭","Lá","Si♭","Si"];
const roots = ["Dó","Ré","Mi","Fá","Sol","Lá","Si"];
const letters = ["C","D","E","F","G","A","B"];
const modes = ["Palhetada","Acorde","Nota"];
const keys = new Map();
const degrees = ["Fundamental", "Terça", "Quinta"];
const offsets = [0, 2, 4, 5, 7, 9, 11];
const accidentals = ["♭♭", "♭", "", "♯", "♯♯"];
const degreeCells = [];
const black = new Set([1,3,6,8,10]);
const pitches = Array.from({length:38}, (_, i) => i + 55);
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
for (const degree of degrees) {
  const cell = document.createElement("li");
  const index = document.createElement("span");
  index.textContent = degree;
  const note = document.createElement("b");
  cell.append(index, note);
  el("strings").append(cell);
  degreeCells.push(note);
}
function draw(state) {
  const live = state.status === "live";
  const active = new Set(live ? state.notes.filter(n => n >= 0) : []);
  const accidental = state.shift < 0 ? "♭" : state.shift > 0 ? "♯" : "";
  const selected = live && state.chord >= 0;
  const single = live && state.mode === 2;
  const reference = selected ? 60 + offsets[state.chord] + state.shift : -1;
  const firstVoice = live ? state.notes.findIndex(n => n >= 0) : -1;
  const root = selected && firstVoice >= 0 ? state.notes[firstVoice] -
    [0, state.minor ? 3 : 4, 7][firstVoice % 3] - 12 * Math.floor(firstVoice / 3) : reference;
  const intervals = [0, state.minor ? 3 : 4, 7];
  function note(n) {
    if (n < 0) return "—";
    const degree = intervals.findIndex(delta => (n - root - delta) % 12 === 0);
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
  el("status").textContent = live ? "Instrumento conectado" : state.status === "offline" ? "USB desconectado ou ocupado" : "Aguardando instrumento";
  el("status").classList.toggle("live", live);
  el("choice").textContent = single ? "Nota selecionada" : "Acorde selecionado";
  el("chord").textContent = selected ? letters[state.chord] + accidental + (state.minor && !single ? "m" : "") : "—";
  el("name").textContent = selected ? roots[state.chord] + accidental + (single ? "" : state.minor ? " menor" : " maior") : live ? "Toque uma tecla" : "Aguardando a placa";
  const sounding = [...active].map(note).join(" · ") || "—";
  el("pitch").textContent = sounding;
  el("mode").textContent = "Modo · " + (live ? modes[state.mode] : "—");
  el("notes").textContent = active.size === 1 ? "1 voz" : active.size + " vozes";
  for (const [n,key] of keys) {
    key.classList.toggle("active", active.has(n));

  }
  el("composition").textContent = single ? "Nota selecionada" : "Notas da tríade";
  degreeCells.forEach((cell, i) => {
    const n = selected ? root + intervals[i] : -1;
    cell.parentElement.hidden = single && i > 0;
    cell.textContent = active.size ? note(n) : note(n).replace(/-?\d+$/, "");
    cell.parentElement.classList.toggle("on", active.has(n) || active.has(n + 12));
  });
}
// A public HTTPS page reads the user's port locally. The Python server explicitly
// identifies itself in the HTML and supplies the original automatic USB bridge.
function parseUsbLine(line) {
  const fields = line.trim().split(/\s+/);
  if (fields.length !== 12 || fields.shift() !== "~V1" || !fields.every(f => /^-?\d{1,3}$/.test(f))) return null;
  const [mode, chord, shift, minor, pitch, ...notes] = fields.map(Number);
  if (mode < 0 || mode > 2 || chord < -1 || chord > 6 || Math.abs(shift) > 1 ||
      minor < 0 || minor > 1 || ![pitch, ...notes].every(n => n >= -1 && n <= 127)) return null;
  return {status:"live", mode, chord, shift, minor, pitch, notes};
}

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
      port = await navigator.serial.requestPort({filters:[{usbVendorId:0x10c4, usbProductId:0xea60}]});
      await port.open({baudRate:115200});
      opened = true;
      await port.setSignals({dataTerminalReady:false, requestToSend:false});
      reader = port.readable.getReader();
      button.textContent = "Desconectar";
      button.disabled = false;
      draw({status:"waiting"});
      const decoder = new TextDecoder();
      let tail = "", last = Date.now();
      timer = setInterval(() => {
        if (Date.now() - last > 2000) draw({status:"waiting"});
      }, 500);
      for (;;) {
        const {value, done} = await reader.read();
        if (done) break;
        const lines = (tail + decoder.decode(value, {stream:true})).split("\n");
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
      if (opened) {
        try { await port.close(); } catch { /* A removed device is already closed. */ }
      }
      draw({status:"offline"});
      el("status").textContent = message;
      button.textContent = "Conectar USB";
      button.disabled = false;
    }
  };
}

draw({status:"waiting"});
if (document.documentElement.hasAttribute("data-local-bridge")) {
  const events = new EventSource("/events");
  events.onmessage = event => draw(JSON.parse(event.data));
  events.onerror = () => draw({status:"offline"});
} else {
  startBrowserUsb();
}
