"use strict";
const proto = globalThis.SevenChordProtocol;
const el = id => document.getElementById(id);
const sharp = ["Dó", "Dó♯", "Ré", "Ré♯", "Mi", "Fá", "Fá♯", "Sol", "Sol♯", "Lá", "Lá♯", "Si"];
const flat = ["Dó", "Ré♭", "Ré", "Mi♭", "Mi", "Fá", "Sol♭", "Sol", "Lá♭", "Lá", "Si♭", "Si"];
const roots = ["Dó", "Ré", "Mi", "Fá", "Sol", "Lá", "Si"];
const letters = ["C", "D", "E", "F", "G", "A", "B"];
const modes = ["Palhetada", "Acorde", "Nota"];
const jingleNames = ["Noite Feliz", "Desejamos um Feliz Natal", "Bate o Sino"];
const jingleForMode = [2, 1, 0]; /* Palhetada -> Bate o Sino, Acorde -> Desejamos, Nota -> Noite Feliz */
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
let lastBoardMode = -1;
let activeTransport = null; // null | "bridge" | "usb" | "ble"
let serialPort = null;
let bleCmdChar = null;

function transportLabel() {
  if (activeTransport === "ble") return "Instrumento conectado (Bluetooth)";
  if (activeTransport === "usb") return "Instrumento conectado (USB)";
  return "Instrumento conectado";
}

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

  el("status").textContent = live ? transportLabel() :
    state.status === "offline" ? "Instrumento desconectado" : "Aguardando instrumento";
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

  const polySimultaneous = live && state.pitch < 0;
  el("legend-arp").hidden = polySimultaneous;
  for (const [n, key] of keys) {
    const isActive = active.has(n);
    const isSounding = isActive && (polySimultaneous || n === state.pitch);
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
  if (!live) {
    lastBoardMode = -1;
  } else if (jingleId >= 0 && jingleId < jingleNames.length) {
    el("jingle-select").value = String(jingleId);
  } else if (state.mode !== lastBoardMode && state.mode >= 0 && state.mode < jingleForMode.length) {
    el("jingle-select").value = String(jingleForMode[state.mode]);
    lastBoardMode = state.mode;
  }
  const canControl = live && (
    activeTransport === "bridge" ||
    (activeTransport === "usb" && Boolean(serialPort && serialPort.writable)) ||
    (activeTransport === "ble" && Boolean(bleCmdChar))
  );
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
    const chosenTitle = jingleNames[Number(el("jingle-select").value)] || "jingle";
    el("jingle-state").textContent = canControl ?
      (repeatOn ? `Pronto (${chosenTitle}) · repetição em loop ativada` : `Pronto para tocar ${chosenTitle} na placa`) :
      "Conecte via USB ou Bluetooth para tocar ou repetir na placa";
  }
  if (live) {
    el("jingle-repeat").checked = repeatOn;
  }
}

const isLocalBridge = document.documentElement.hasAttribute("data-local-bridge");

async function sendJingleCommand(action, song, repeat) {
  if (activeTransport === "bridge") {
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
  const wire = proto.formatJingleCommand(action, song, repeat);
  if (!wire) return;
  const bytes = new TextEncoder().encode(wire);
  if (activeTransport === "usb" && serialPort && serialPort.writable) {
    const writer = serialPort.writable.getWriter();
    try {
      await writer.write(bytes);
    } finally {
      writer.releaseLock();
    }
    return;
  }
  if (activeTransport === "ble" && bleCmdChar) {
    if (typeof bleCmdChar.writeValueWithoutResponse === "function") {
      await bleCmdChar.writeValueWithoutResponse(bytes);
    } else {
      await bleCmdChar.writeValue(bytes);
    }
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
    el("jingle-state").textContent = "Falha ao enviar o comando para a placa.";
  }
});

el("jingle-select").addEventListener("change", () => {
  if (lastLiveState && currentJingle < 0) {
    draw(lastLiveState);
  }
});

el("jingle-repeat").addEventListener("change", async () => {
  const repeat = el("jingle-repeat").checked;
  try {
    await sendJingleCommand("repeat", 0, repeat);
  } catch {
    el("jingle-state").textContent = "Falha ao atualizar a repetição na placa.";
  }
});

function syncConnectionButtons() {
  const usbBtn = el("connect-usb");
  const bleBtn = el("connect-ble");
  const usbActive = activeTransport === "usb";
  const bleActive = activeTransport === "ble";
  usbBtn.textContent = usbActive ? "Desconectar USB" : "Conectar USB";
  usbBtn.classList.toggle("active-link", usbActive);
  bleBtn.textContent = bleActive ? "Desconectar Bluetooth" : "Conectar Bluetooth";
  bleBtn.classList.toggle("active-link", bleActive);
  usbBtn.disabled = bleActive;
  bleBtn.disabled = usbActive;
}

function startBrowserTransports() {
  const usbBtn = el("connect-usb");
  const bleBtn = el("connect-ble");
  const hasUsb = Boolean(navigator.serial);
  const hasBle = Boolean(navigator.bluetooth);

  if (!hasUsb && !hasBle) {
    el("status").textContent = "Abra no Chrome ou Edge (desktop ou Android) para conectar via USB ou Bluetooth.";
    return;
  }

  let usbReader = null;
  if (hasUsb) {
    usbBtn.hidden = false;
    usbBtn.onclick = async () => {
      usbBtn.disabled = true;
      if (usbReader) {
        try { await usbReader.cancel(); } catch { /* USB may already be unplugged. */ }
        return;
      }
      let port, timer, opened = false;
      let message = "USB desconectado";
      try {
        port = await navigator.serial.requestPort({
          filters: [
            { usbVendorId: 0x10c4, usbProductId: 0xea60 },
            { usbVendorId: 0x1a86, usbProductId: 0x7523 },
          ],
        });
        await port.open({ baudRate: 115200 });
        opened = true;
        serialPort = port;
        activeTransport = "usb";
        syncConnectionButtons();
        await port.setSignals({ dataTerminalReady: false, requestToSend: false });
        usbReader = port.readable.getReader();
        draw({ status: "waiting" });
        const decoder = new TextDecoder();
        let last = Date.now();
        const assembler = proto.createLineAssembler(line => {
          const state = proto.parseFrame(line);
          if (state) {
            last = Date.now();
            draw(state);
          }
        });
        timer = setInterval(() => {
          if (Date.now() - last > 2000) draw({ status: "waiting" });
        }, 500);
        for (;;) {
          const { value, done } = await usbReader.read();
          if (done) break;
          assembler.push(decoder.decode(value, { stream: true }));
        }
      } catch (error) {
        message = error.name === "NotFoundError" ? "Nenhuma porta USB selecionada" :
          "USB indisponível. Feche outros visores desta placa e reconecte.";
      } finally {
        clearInterval(timer);
        if (usbReader) usbReader.releaseLock();
        usbReader = null;
        serialPort = null;
        activeTransport = null;
        if (opened) {
          try { await port.close(); } catch { /* A removed device is already closed. */ }
        }
        draw({ status: "offline" });
        el("status").textContent = message;
        syncConnectionButtons();
      }
    };
  }

  let bleDevice = null;
  let bleStateChar = null;
  let bleTimer = null;
  let bleNotifyHandler = null;

  function cleanupBle(message) {
    clearInterval(bleTimer);
    bleTimer = null;
    if (bleStateChar && bleNotifyHandler) {
      try {
        bleStateChar.removeEventListener("characteristicvaluechanged", bleNotifyHandler);
      } catch { /* Ignore cleanup on closed GATT link. */ }
    }
    bleStateChar = null;
    bleCmdChar = null;
    bleNotifyHandler = null;
    bleDevice = null;
    if (activeTransport === "ble") {
      activeTransport = null;
    }
    draw({ status: "offline" });
    el("status").textContent = message;
    syncConnectionButtons();
  }

  if (hasBle) {
    bleBtn.hidden = false;
    bleBtn.onclick = async () => {
      if (bleDevice && bleDevice.gatt && bleDevice.gatt.connected) {
        bleBtn.disabled = true;
        bleDevice.gatt.disconnect();
        return;
      }
      bleBtn.disabled = true;
      usbBtn.disabled = true;
      el("status").textContent = "Procurando SevenChord via Bluetooth...";
      try {
        const device = await navigator.bluetooth.requestDevice({
          filters: [
            { name: "SevenChord" },
            { services: [proto.BLE_MIDI_SERVICE_UUID] },
          ],
          optionalServices: [proto.BLE_VIEW_SERVICE_UUID, proto.BLE_MIDI_SERVICE_UUID],
        });
        const server = await device.gatt.connect();
        const service = await server.getPrimaryService(proto.BLE_VIEW_SERVICE_UUID);
        const stateChar = await service.getCharacteristic(proto.BLE_VIEW_STATE_UUID);
        const cmdChar = await service.getCharacteristic(proto.BLE_VIEW_CMD_UUID);

        bleDevice = device;
        bleStateChar = stateChar;
        bleCmdChar = cmdChar;
        activeTransport = "ble";
        syncConnectionButtons();

        const decoder = new TextDecoder();
        let last = Date.now();
        const assembler = proto.createLineAssembler(line => {
          const state = proto.parseFrame(line);
          if (state) {
            last = Date.now();
            draw(state);
          }
        });

        device.addEventListener("gattserverdisconnected", () => {
          cleanupBle("Bluetooth desconectado");
        }, { once: true });

        bleNotifyHandler = event => {
          const dv = event.target.value;
          if (!dv) return;
          assembler.push(decoder.decode(dv));
        };
        stateChar.addEventListener("characteristicvaluechanged", bleNotifyHandler);
        await stateChar.startNotifications();

        try {
          const initial = await stateChar.readValue();
          assembler.push(decoder.decode(initial));
        } catch { /* Notifications will populate on the next heartbeat. */ }

        bleTimer = setInterval(() => {
          if (Date.now() - last > 3000) draw({ status: "waiting" });
        }, 1000);
      } catch (error) {
        if (bleDevice && bleDevice.gatt && bleDevice.gatt.connected) {
          bleDevice.gatt.disconnect();
        }
        const message = error.name === "NotFoundError" ? "Nenhum dispositivo Bluetooth selecionado" :
          "Bluetooth indisponível. Verifique se a placa está ligada e próxima (ou use USB).";
        cleanupBle(message);
      }
    };
  }

  syncConnectionButtons();
}

draw({ status: "waiting" });
if (isLocalBridge) {
  activeTransport = "bridge";
  const events = new EventSource("/events");
  events.onmessage = event => draw(JSON.parse(event.data));
  events.onerror = () => draw({ status: "offline" });
} else {
  startBrowserTransports();
}
