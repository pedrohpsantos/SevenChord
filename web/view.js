"use strict";

const proto = globalThis.SevenChordProtocol;
const el = id => document.getElementById(id);

const sharp = ["Dó", "Dó♯", "Ré", "Ré♯", "Mi", "Fá", "Fá♯", "Sol", "Sol♯", "Lá", "Lá♯", "Si"];
const flat = ["Dó", "Ré♭", "Ré", "Mi♭", "Mi", "Fá", "Sol♭", "Sol", "Lá♭", "Lá", "Si♭", "Si"];
const roots = ["Dó", "Ré", "Mi", "Fá", "Sol", "Lá", "Si"];
const letters = ["C", "D", "E", "F", "G", "A", "B"];
const modes = ["Palhetada", "Acorde", "Nota"];
const jingleNames = ["Noite Feliz", "All I Want for Christmas Is You", "Last Christmas"];
const jingleForMode = [2, 1, 0];
const degrees = [
  { num: "1", title: "1 · Fundamental" },
  { num: "3", title: "3 · Terça" },
  { num: "5", title: "5 · Quinta" },
];
const offsets = [0, 2, 4, 5, 7, 9, 11];
const accidentals = ["♭♭", "♭", "", "♯", "♯♯"];
const black = new Set([1, 3, 6, 8, 10]);
const pitches = Array.from({ length: 38 }, (_, i) => i + 55);
const whites = pitches.filter(n => !black.has(n % 12)).length;

const keys = new Map();
const degreeCells = [];
const guitarRows = [];

// Build 38-key piano with degree badge + note label (never color-only: WCAG 1.4.1).
let whiteCount = 0;
for (const n of pitches) {
  const key = document.createElement("span");
  key.className = "key";
  const deg = document.createElement("span");
  deg.className = "key-degree";
  deg.setAttribute("aria-hidden", "true");
  const lbl = document.createElement("span");
  lbl.className = "key-label";
  const isC = n % 12 === 0;
  const baseLabel = isC ? "Dó" + (Math.floor(n / 12) - 1) : "";
  lbl.textContent = baseLabel;

  if (black.has(n % 12)) {
    key.classList.add("black");
    key.style.left = (100 * whiteCount / whites) + "%";
    key.style.width = (62 / whites) + "%";
  } else {
    whiteCount++;
  }
  key.append(deg, lbl);
  keys.set(n, { el: key, deg, lbl, baseLabel });
  el("keys").append(key);
}

// Build 6-string guitar view.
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
  wire.setAttribute("aria-hidden", "true");
  const noteBadge = document.createElement("span");
  noteBadge.className = "g-note";
  noteBadge.textContent = "—";
  li.append(label, wire, noteBadge);
  el("guitar-strings").append(li);
  guitarRows.push({ li, wire, noteBadge });
});

// Build triad degree cards with frequency and active status text.
for (const deg of degrees) {
  const cell = document.createElement("li");
  const meta = document.createElement("div");
  meta.className = "degree-meta";
  const title = document.createElement("span");
  title.className = "degree-title";
  title.textContent = deg.title;
  const hz = document.createElement("span");
  hz.className = "degree-hz";
  hz.textContent = "— Hz";
  meta.append(title, hz);

  const right = document.createElement("div");
  right.className = "degree-right";
  const note = document.createElement("b");
  note.textContent = "—";
  const stateTag = document.createElement("span");
  stateTag.className = "degree-state";
  stateTag.textContent = "Inativa";
  right.append(note, stateTag);

  cell.append(meta, right);
  el("strings").append(cell);
  degreeCells.push({ li: cell, note, hz, stateTag, degNum: deg.num });
}

// Persistent accessibility preferences.
const PREFS_KEY = "sevenchord.a11y.v1";
const mediaReduced = window.matchMedia ? window.matchMedia("(prefers-reduced-motion: reduce)") : { matches: false };
const prefs = {
  theme: "auto",
  scale: "md",
  voice: false,
  audio: false,
  haptics: false,
  reduceMotion: Boolean(mediaReduced.matches),
  shortcuts: true,
  wavePaused: false,
};

function loadPrefs() {
  try {
    const raw = localStorage.getItem(PREFS_KEY);
    if (!raw) return;
    const saved = JSON.parse(raw);
    if (["auto", "light", "dark", "hc"].includes(saved.theme)) prefs.theme = saved.theme;
    if (["md", "lg", "xl"].includes(saved.scale)) prefs.scale = saved.scale;
    if (typeof saved.voice === "boolean") prefs.voice = saved.voice;
    if (typeof saved.audio === "boolean") prefs.audio = saved.audio;
    if (typeof saved.haptics === "boolean") prefs.haptics = saved.haptics;
    if (typeof saved.reduceMotion === "boolean") prefs.reduceMotion = saved.reduceMotion;
    if (typeof saved.shortcuts === "boolean") prefs.shortcuts = saved.shortcuts;
  } catch { /* Storage unavailable in private contexts. */ }
}

function savePrefs() {
  try {
    localStorage.setItem(PREFS_KEY, JSON.stringify({
      theme: prefs.theme,
      scale: prefs.scale,
      voice: prefs.voice,
      audio: prefs.audio,
      haptics: prefs.haptics,
      reduceMotion: prefs.reduceMotion,
      shortcuts: prefs.shortcuts,
    }));
  } catch { /* Ignore storage quota/privacy restrictions. */ }
}

function isMotionReduced() {
  return prefs.reduceMotion || Boolean(mediaReduced.matches);
}

function applyPrefs() {
  const rootEl = document.documentElement;
  if (prefs.theme === "auto") {
    rootEl.removeAttribute("data-theme");
  } else {
    rootEl.setAttribute("data-theme", prefs.theme);
  }
  if (prefs.scale === "md") {
    rootEl.removeAttribute("data-scale");
  } else {
    rootEl.setAttribute("data-scale", prefs.scale);
  }
  if (prefs.reduceMotion) {
    rootEl.setAttribute("data-motion", "reduce");
  } else {
    rootEl.removeAttribute("data-motion");
  }

  el("pref-theme").value = prefs.theme;
  el("pref-scale").value = prefs.scale;
  el("pref-voice").setAttribute("aria-pressed", String(prefs.voice));
  el("pref-audio").setAttribute("aria-pressed", String(prefs.audio));
  el("pref-haptics").setAttribute("aria-pressed", String(prefs.haptics));
  el("pref-motion").setAttribute("aria-pressed", String(prefs.reduceMotion));
  el("pref-shortcuts").checked = prefs.shortcuts;
  el("wave-pause").textContent = prefs.wavePaused ? "Retomar onda" : "Pausar onda";

  if ("vibrate" in navigator) {
    el("pref-haptics").hidden = false;
  }
  drawWaveFrame(performance.now());
}

// Debounced polite screen-reader + optional Web Speech pt-BR announcer (WCAG 4.1.3).
let announceTimer = null;
let lastAnnouncementKey = "";

function announceStatus(message, urgent) {
  const target = el(urgent ? "sr-alert" : "sr-announcer");
  if (!target || !message) return;
  target.textContent = "";
  requestAnimationFrame(() => {
    target.textContent = message;
  });
}

function scheduleMusicalAnnouncement(key, message) {
  if (!message || key === lastAnnouncementKey) return;
  lastAnnouncementKey = key;
  clearTimeout(announceTimer);
  announceTimer = setTimeout(() => {
    announceStatus(message, false);
    if (prefs.voice && "speechSynthesis" in window) {
      try {
        window.speechSynthesis.cancel();
        const utt = new SpeechSynthesisUtterance(message);
        utt.lang = "pt-BR";
        utt.rate = 1.08;
        window.speechSynthesis.speak(utt);
      } catch { /* Speech synthesis optional. */ }
    }
  }, 180);
}

// Optional Web Audio acoustic plucked-string synthesizer (12-TET, dynamic filter + wooden body).
let audioCtx = null;
let audioMasterBus = null;
let pluckNoiseBuffer = null;
let activeVoices = [];

function ensureAudioContext() {
  const AudioCtx = window.AudioContext || window.webkitAudioContext;
  if (!AudioCtx) return null;
  if (!audioCtx) {
    audioCtx = new AudioCtx();
    // Wooden acoustic guitar body resonance + warm high-frequency smoothing.
    const body = audioCtx.createBiquadFilter();
    body.type = "peaking";
    body.frequency.value = 230;
    body.Q.value = 1.1;
    body.gain.value = 3.5;

    const warmth = audioCtx.createBiquadFilter();
    warmth.type = "lowpass";
    warmth.frequency.value = 3800;
    warmth.Q.value = 0.65;

    const masterGain = audioCtx.createGain();
    masterGain.gain.value = 0.92;

    body.connect(warmth);
    warmth.connect(masterGain);
    masterGain.connect(audioCtx.destination);
    audioMasterBus = body;

    // 22 ms soft exponential pluck transient buffer (tactile finger/pick attack on strings).
    const len = Math.max(1, Math.floor(audioCtx.sampleRate * 0.022));
    pluckNoiseBuffer = audioCtx.createBuffer(1, len, audioCtx.sampleRate);
    const data = pluckNoiseBuffer.getChannelData(0);
    for (let i = 0; i < len; i++) {
      const env = Math.pow(1 - i / len, 2.2);
      data[i] = (Math.random() * 2 - 1) * env;
    }
  }
  if (audioCtx.state === "suspended") {
    audioCtx.resume().catch(() => {});
  }
  return audioCtx;
}

function stopBrowserAudio(releaseTau) {
  const now = audioCtx ? audioCtx.currentTime : 0;
  const tau = typeof releaseTau === "number" ? releaseTau : 0.095;
  const stopAfter = Math.max(0.18, tau * 3.6);
  for (const voice of activeVoices) {
    try {
      voice.gain.gain.cancelScheduledValues(now);
      voice.gain.gain.setTargetAtTime(0.0001, now, tau);
      for (const node of voice.nodes) {
        try {
          node.stop(now + stopAfter);
        } catch { /* Already scheduled or stopped. */ }
      }
    } catch { /* Already stopped. */ }
  }
  activeVoices = [];
}

const STRUM_STRING_TAPER = [1.0, 0.95, 0.88, 0.76, 0.66, 0.58];

function playBrowserNotes(midiNotes, isStrum, upStroke, velocity) {
  if (!prefs.audio) return;
  const ctx = ensureAudioContext();
  if (!ctx || !audioMasterBus) return;
  stopBrowserAudio(isStrum ? 0.14 : 0.11);
  const valid = midiNotes.filter(n => n >= 0 && n <= 127);
  if (!valid.length) return;

  const indexed = valid.map((n, pos) => ({ n, pos }));
  const ordered = (isStrum && upStroke) ? [...indexed].reverse() : indexed;
  const velNorm = Math.min(1, Math.max(0.35, (typeof velocity === "number" ? velocity : 100) / 115));
  const now = ctx.currentTime;
  const baseVoice = (0.27 / Math.sqrt(ordered.length)) * velNorm;

  ordered.forEach(({ n, pos }, idx) => {
    const spread = isStrum ? 0.038 : 0.005;
    const start = now + idx * spread;
    const freq = proto.midiToFreqHz(n);
    if (!freq) return;

    const taper = isStrum ? (STRUM_STRING_TAPER[pos] ?? 0.65) : 1.0;
    const perVoice = baseVoice * taper;

    // Warm nylon acoustic string core: velvety triangle + subtle sawtooth into soft dynamic lowpass.
    const oscBody = ctx.createOscillator();
    const oscHarm = ctx.createOscillator();
    const harmMix = ctx.createGain();
    const stringFilter = ctx.createBiquadFilter();
    const amp = ctx.createGain();

    const detuneCents = (idx - (ordered.length - 1) / 2) * 1.1;
    oscBody.type = "triangle";
    oscBody.frequency.setValueAtTime(freq, start);
    oscBody.detune.setValueAtTime(detuneCents, start);

    oscHarm.type = "sawtooth";
    oscHarm.frequency.setValueAtTime(freq, start);
    oscHarm.detune.setValueAtTime(-detuneCents, start);
    harmMix.gain.setValueAtTime(0.15, start);

    // Gentle nylon-string brightness sweep (warm finger brush settling into wooden resonance).
    const brightPeak = Math.min(3600, freq * (3.4 + 2.0 * velNorm));
    const warmTail = Math.min(1150, Math.max(380, freq * 1.75));
    stringFilter.type = "lowpass";
    stringFilter.Q.setValueAtTime(0.95, start);
    stringFilter.frequency.setValueAtTime(brightPeak, start);
    stringFilter.frequency.exponentialRampToValueAtTime(warmTail, start + 0.52);

    // Silky 14 ms nylon thumb attack + natural singing acoustic decay.
    amp.gain.setValueAtTime(0.0001, start);
    amp.gain.linearRampToValueAtTime(perVoice, start + 0.014);
    amp.gain.exponentialRampToValueAtTime(perVoice * 0.58, start + 0.55);
    if (isStrum) {
      amp.gain.exponentialRampToValueAtTime(0.0001, start + 1.65);
    } else {
      amp.gain.exponentialRampToValueAtTime(perVoice * 0.44, start + 1.5);
    }

    oscBody.connect(stringFilter);
    oscHarm.connect(harmMix);
    harmMix.connect(stringFilter);
    stringFilter.connect(amp);
    amp.connect(audioMasterBus);

    const nodes = [oscBody, oscHarm];

    // Delicate nylon-finger brush transient for organic acoustic string onset.
    if (pluckNoiseBuffer) {
      const pluckSrc = ctx.createBufferSource();
      pluckSrc.buffer = pluckNoiseBuffer;
      const pluckBand = ctx.createBiquadFilter();
      pluckBand.type = "bandpass";
      pluckBand.frequency.setValueAtTime(Math.min(2000, Math.max(700, freq * 1.9)), start);
      pluckBand.Q.setValueAtTime(1.5, start);
      const pluckGain = ctx.createGain();
      pluckGain.gain.setValueAtTime(perVoice * 0.11, start);
      pluckGain.gain.exponentialRampToValueAtTime(0.0001, start + 0.022);
      pluckSrc.connect(pluckBand);
      pluckBand.connect(pluckGain);
      pluckGain.connect(audioMasterBus);
      pluckSrc.start(start);
      nodes.push(pluckSrc);
    }

    oscBody.start(start);
    oscHarm.start(start);
    if (isStrum) {
      oscBody.stop(start + 1.7);
      oscHarm.stop(start + 1.7);
    }
    activeVoices.push({ nodes, gain: amp });
  });
}

// Real-time Harmonic Sound Oscilloscope (deaf & visual learners).
let waveFreqs = [];
let waveRaf = null;

function drawWaveFrame(nowMs) {
  const canvas = el("wave-canvas");
  if (!canvas) return;
  const ctx = canvas.getContext("2d");
  if (!ctx) return;
  const w = canvas.width;
  const h = canvas.height;
  const styles = getComputedStyle(document.documentElement);
  const gridColor = styles.getPropertyValue("--wave-grid").trim() || "rgba(16,42,34,0.14)";
  const lineColor = styles.getPropertyValue("--wave-line").trim() || "#0f5f7a";
  const glowColor = styles.getPropertyValue("--wave-glow").trim() || "rgba(15,95,122,0.28)";

  ctx.clearRect(0, 0, w, h);

  ctx.strokeStyle = gridColor;
  ctx.lineWidth = 1;
  ctx.beginPath();
  ctx.moveTo(0, h / 2);
  ctx.lineTo(w, h / 2);
  for (let i = 1; i < 8; i++) {
    const x = (w / 8) * i;
    ctx.moveTo(x, 10);
    ctx.lineTo(x, h - 10);
  }
  ctx.stroke();

  if (!waveFreqs.length) {
    ctx.strokeStyle = lineColor;
    ctx.lineWidth = 2;
    ctx.beginPath();
    ctx.moveTo(0, h / 2);
    ctx.lineTo(w, h / 2);
    ctx.stroke();
    return;
  }

  const animate = !prefs.wavePaused && !isMotionReduced();
  const phaseShift = animate ? (nowMs / 1000) * 1.8 : 0;
  const spanSeconds = 0.016;
  const amp = (h * 0.36) / Math.sqrt(waveFreqs.length);

  ctx.save();
  ctx.strokeStyle = glowColor;
  ctx.lineWidth = 6;
  ctx.beginPath();
  for (let x = 0; x <= w; x += 3) {
    const t = (x / w) * spanSeconds;
    let sum = 0;
    for (let i = 0; i < waveFreqs.length; i++) {
      const omega = 2 * Math.PI * waveFreqs[i] * t + phaseShift * (1 + i * 0.15);
      sum += 0.72 * Math.sin(omega) + 0.20 * Math.sin(2 * omega) + 0.08 * Math.sin(3 * omega);
    }
    const y = h / 2 - sum * amp;
    if (x === 0) ctx.moveTo(x, y);
    else ctx.lineTo(x, y);
  }
  ctx.stroke();

  ctx.strokeStyle = lineColor;
  ctx.lineWidth = 2.4;
  ctx.stroke();
  ctx.restore();
}

function updateWaveLoop() {
  const shouldRun = waveFreqs.length > 0 && !prefs.wavePaused && !isMotionReduced();
  if (shouldRun && !waveRaf) {
    const tick = ts => {
      drawWaveFrame(ts);
      if (waveFreqs.length > 0 && !prefs.wavePaused && !isMotionReduced()) {
        waveRaf = requestAnimationFrame(tick);
      } else {
        waveRaf = null;
      }
    };
    waveRaf = requestAnimationFrame(tick);
  } else if (!shouldRun) {
    if (waveRaf) {
      cancelAnimationFrame(waveRaf);
      waveRaf = null;
    }
    drawWaveFrame(performance.now());
  }
}

// App state.
let previewGuitar = false;
let currentShowGuitar = false;
let lastLiveState = null;
let currentBoardJingle = -1;
let lastSyncedBoardJingle = -1;
let lastBoardMode = -1;
let lastChordSignature = "";
let lastLiveAudioSig = "";
let activeTransport = null; // null | "bridge" | "usb" | "ble"
let serialPort = null;
let bleCmdChar = null;

const practice = {
  active: false,
  mode: 1,
  chord: -1,
  minor: 0,
  shift: 0,
  notes: [-1, -1, -1, -1, -1, -1],
  strumTimers: [],
};

// Browser-native Christmas jingle sequencer (exact mirror of firmware sc_jingle.c).
const localJingle = {
  playing: false,
  song: 1,
  repeat: false,
  startMs: 0,
  lastStepId: -1,
  timer: null,
  progress: 0,
};

function clearPracticeTimers() {
  for (const id of practice.strumTimers) clearTimeout(id);
  practice.strumTimers = [];
}

function stopLocalJingle(keepPracticeState) {
  if (localJingle.timer) {
    clearInterval(localJingle.timer);
    localJingle.timer = null;
  }
  const wasPlaying = localJingle.playing;
  localJingle.playing = false;
  localJingle.lastStepId = -1;
  localJingle.progress = 0;
  if (wasPlaying) {
    stopBrowserAudio();
    if (!keepPracticeState) {
      practice.active = false;
      practice.chord = -1;
      practice.notes = [-1, -1, -1, -1, -1, -1];
    }
    if (!lastLiveState) {
      draw({ status: "waiting" });
    }
  }
}

function tickLocalJingle() {
  if (!localJingle.playing || lastLiveState) {
    stopLocalJingle(true);
    return;
  }
  let elapsed = performance.now() - localJingle.startMs;
  let frame = proto.evalJingleFrame(localJingle.song, elapsed);
  if (!frame) {
    if (localJingle.repeat) {
      localJingle.startMs = performance.now();
      localJingle.lastStepId = -1;
      elapsed = 0;
      frame = proto.evalJingleFrame(localJingle.song, 0);
    } else {
      stopLocalJingle(false);
      announceStatus(`Jingle ${jingleNames[localJingle.song]} concluído`, false);
      return;
    }
  }
  if (!frame) {
    stopLocalJingle(false);
    return;
  }

  localJingle.progress = Math.round(frame.progress * 100);
  practice.active = true;
  practice.mode = frame.mode;
  practice.chord = frame.chord;
  practice.minor = frame.minor;
  practice.shift = frame.shift;
  practice.notes = frame.notes;
  previewGuitar = frame.mode === 0;

  const hasSound = frame.notes.some(n => n >= 0);
  // Let strings crossfade seamlessly across the brief 10-15 ms visual step gap instead of chopping!
  if (hasSound && frame.stepId !== localJingle.lastStepId) {
    localJingle.lastStepId = frame.stepId;
    const playSet = frame.mode === 0 ?
      proto.buildChordNotes(frame.chord, Boolean(frame.minor), 0, 0) :
      frame.notes;
    playBrowserNotes(playSet, frame.mode === 0, frame.up, frame.velocity);
  }
  draw({ status: "waiting" });
}

function startLocalJingle(songId) {
  clearPracticeTimers();
  stopLocalJingle(true);
  // Automatically enable site sound on explicit jingle play so the user hears it right away.
  if (!prefs.audio) {
    prefs.audio = true;
    applyPrefs();
    savePrefs();
  }
  ensureAudioContext();
  localJingle.song = songId;
  localJingle.repeat = el("jingle-repeat").checked;
  localJingle.playing = true;
  localJingle.startMs = performance.now();
  localJingle.lastStepId = -1;
  localJingle.progress = 0;
  tickLocalJingle();
  localJingle.timer = setInterval(tickLocalJingle, 25);
  announceStatus(`Tocando ${jingleNames[songId]} no navegador`, false);
}

function transportLabel() {
  if (activeTransport === "ble") return "Conectado via Bluetooth";
  if (activeTransport === "usb") return "Conectado via USB";
  return "Conectado (ponte local)";
}

function setInstrumentView(showGuitar, live) {
  const apply = () => {
    el("keys-wrap").hidden = showGuitar;
    el("legend-keys").hidden = showGuitar;
    el("guitar-wrap").hidden = !showGuitar;
    el("legend-guitar").hidden = !showGuitar;
    el("panel-title").textContent = showGuitar ? "Violão · 6 cordas (Modo Palhetada)" : "Notas ativas no teclado";
    const previewBtn = el("preview-toggle");
    previewBtn.hidden = live;
    previewBtn.textContent = showGuitar ? "Ver teclado (38 teclas)" : "Ver violão (6 cordas)";
  };

  if (showGuitar !== currentShowGuitar && document.startViewTransition && !isMotionReduced()) {
    currentShowGuitar = showGuitar;
    document.startViewTransition(apply);
  } else {
    currentShowGuitar = showGuitar;
    apply();
  }
}

function syncPadButtons(state, isLive) {
  document.querySelectorAll("[data-pad-mode]").forEach(btn => {
    const m = Number(btn.dataset.padMode);
    btn.setAttribute("aria-pressed", String(state.mode === m));
    btn.disabled = isLive;
  });

  document.querySelectorAll("[data-chord]").forEach(btn => {
    const c = Number(btn.dataset.chord);
    const active = state.chord === c;
    btn.setAttribute("aria-pressed", String(!isLive && active));
    btn.classList.toggle("live-active", isLive && active);
    btn.disabled = isLive;
  });

  const activeVar = state.shift > 0 ? "sharp" : state.shift < 0 ? "flat" : state.minor ? "minor" : "major";
  document.querySelectorAll("[data-var]").forEach(btn => {
    btn.setAttribute("aria-pressed", String(btn.dataset.var === activeVar));
    btn.disabled = isLive;
  });

  el("pad-strum").hidden = isLive || state.mode !== 0;
  el("pad-clear").disabled = isLive;
  el("pad-desc").textContent = isLive ?
    "Espelho ao vivo: os botões acompanham em tempo real o que você toca na placa SevenChord." :
    "Modo prática: toque por clique, toque ou teclado (1–7, setas e Espaço). Ative \"Som no site\" para ouvir.";
}

function draw(rawState) {
  const isHardwareLive = rawState.status === "live";
  lastLiveState = isHardwareLive ? rawState : null;
  if (isHardwareLive && localJingle.playing) {
    stopLocalJingle(true);
  }

  const state = isHardwareLive ? rawState : {
    status: rawState.status,
    mode: practice.mode,
    chord: practice.chord,
    shift: practice.shift,
    minor: practice.minor,
    pitch: -1,
    notes: practice.active ? practice.notes : [-1, -1, -1, -1, -1, -1],
    jingle: localJingle.playing ? localJingle.song : -1,
    repeat: localJingle.repeat ? 1 : 0,
  };

  const hasMusic = isHardwareLive || practice.active;
  const active = new Set(hasMusic ? state.notes.filter(n => n >= 0) : []);
  const accidental = state.shift < 0 ? "♭" : state.shift > 0 ? "♯" : "";
  const selected = hasMusic && state.chord >= 0;
  const single = state.mode === 2;
  const strum = state.mode === 0;
  const reference = selected ? 60 + offsets[state.chord] + state.shift : -1;
  const firstVoice = hasMusic ? state.notes.findIndex(n => n >= 0) : -1;
  const root = selected && firstVoice >= 0 ? state.notes[firstVoice] -
    [0, state.minor ? 3 : 4, 7][firstVoice % 3] - 12 * Math.floor(firstVoice / 3) : reference;
  const intervals = [0, state.minor ? 3 : 4, 7];

  function note(n) {
    if (n < 0) return "—";
    const degree = intervals.findIndex(delta => ((n - root - delta) % 12 + 12) % 12 === 0);
    if (selected && degree >= 0) {
      const index = state.chord + 2 * degree;
      const letter = index % 7;
      const natural = 60 + offsets[letter] + 12 * Math.floor(index / 7);
      const alteration = reference + intervals[degree] - natural;
      return roots[letter] + accidentals[alteration + 2] + (Math.floor((n - alteration) / 12) - 1);
    }
    const names = state.shift < 0 ? flat : sharp;
    return names[n % 12] + (Math.floor(n / 12) - 1);
  }

  function degreeForNote(n) {
    if (!selected || n < 0) return "";
    const idx = intervals.findIndex(delta => ((n - root - delta) % 12 + 12) % 12 === 0);
    return idx >= 0 ? degrees[idx].num : "";
  }

  // Optional browser audio mirror when user explicitly turns on "Som no site" while connected.
  if (isHardwareLive && prefs.audio) {
    const liveSig = state.notes.join(",");
    if (liveSig !== lastLiveAudioSig) {
      lastLiveAudioSig = liveSig;
      if (active.size > 0) {
        playBrowserNotes([...active], false, false);
      } else {
        stopBrowserAudio();
      }
    }
  } else if (!isHardwareLive) {
    lastLiveAudioSig = "";
  }

  // Connection status with icon + text (never color-only: WCAG 1.4.1).
  const statusEl = el("status");
  const statusIcon = el("status-icon");
  const statusText = el("status-text");
  if (isHardwareLive) {
    statusIcon.textContent = "●";
    statusText.textContent = transportLabel();
  } else if (rawState.status === "offline") {
    statusIcon.textContent = "✕";
    statusText.textContent = "Instrumento desconectado";
  } else {
    statusIcon.textContent = "◌";
    statusText.textContent = "Modo prática (pronto para tocar)";
  }
  statusEl.classList.toggle("live", isHardwareLive);
  statusEl.classList.toggle("offline", rawState.status === "offline");

  // Chord & pitch readout.
  const chordShort = selected ? letters[state.chord] + accidental + (state.minor && !single ? "m" : "") : "—";
  const chordLong = selected ?
    roots[state.chord] + accidental + (single ? "" : state.minor ? " menor" : " maior") :
    isHardwareLive ? "Toque uma tecla na placa" : "Toque uma tecla na bancada ou um jingle";
  const activeList = [...active].sort((a, b) => a - b);
  const sounding = activeList.map(note).join(" · ") || "—";
  const freqsText = activeList.length ?
    activeList.map(n => Math.round(proto.midiToFreqHz(n)) + " Hz").join(" · ") : "—";

  const chordSig = `${state.mode}|${chordShort}|${sounding}`;
  if (chordSig !== lastChordSignature && selected) {
    lastChordSignature = chordSig;
    const chordStrong = el("chord");
    chordStrong.classList.remove("chord-pop");
    void chordStrong.offsetWidth;
    chordStrong.classList.add("chord-pop");

    if (prefs.haptics && "vibrate" in navigator) {
      navigator.vibrate(strum ? 16 : 28);
    }
    if (!localJingle.playing && currentBoardJingle < 0) {
      const speechMsg = proto.buildSpeechAnnouncement(state, chordLong, sounding);
      scheduleMusicalAnnouncement(chordSig, speechMsg);
    }
  } else if (!selected) {
    lastChordSignature = "";
  }

  el("choice").textContent = single ? "Nota selecionada" : "Acorde selecionado";
  el("chord").textContent = chordShort;
  el("name").textContent = chordLong;
  el("pitch").textContent = sounding;
  el("mode").textContent = "Modo · " + modes[state.mode];
  el("freq-summary").textContent = "Frequências · " + freqsText;

  const voiceBadge = el("notes");
  voiceBadge.textContent = activeList.length === 1 ? "1 voz" : activeList.length + " vozes";
  voiceBadge.classList.toggle("active", activeList.length > 0);

  // Physical coach & joystick compass.
  const gesture = proto.describePhysicalGesture(selected ? state : { mode: state.mode, chord: -1 });
  el("coach-key").textContent = gesture.keyLabel;
  el("coach-text").textContent = gesture.summary;
  const compass = el("joy-compass");
  compass.setAttribute("aria-label", `Direção do joystick: ${gesture.joystickLabel}`);
  compass.querySelectorAll(".joy-pt").forEach(pt => {
    pt.classList.toggle("active", pt.dataset.dir === gesture.joystickDir);
  });

  // Harmonic oscilloscope for deaf / visual feedback.
  waveFreqs = activeList.map(n => proto.midiToFreqHz(n)).filter(f => f > 0);
  const waveBadge = el("wave-badge");
  if (waveFreqs.length === 0) {
    waveBadge.textContent = "Silêncio";
    waveBadge.classList.remove("active");
  } else if (waveFreqs.length === 1) {
    waveBadge.textContent = "1 onda pura · " + Math.round(waveFreqs[0]) + " Hz";
    waveBadge.classList.add("active");
  } else {
    waveBadge.textContent = `${waveFreqs.length} ondas simultâneas`;
    waveBadge.classList.add("active");
  }
  updateWaveLoop();

  // Keyboard or Guitar stage (with View Transitions when toggled).
  const showGuitar = isHardwareLive ? strum : (practice.active ? strum : previewGuitar);
  setInstrumentView(showGuitar, isHardwareLive);

  const polySimultaneous = !hasMusic || state.pitch < 0;
  el("legend-arp").hidden = polySimultaneous;
  for (const [n, obj] of keys) {
    const isActive = active.has(n);
    const isSounding = isActive && (polySimultaneous || n === state.pitch);
    obj.el.classList.toggle("active", isActive);
    obj.el.classList.toggle("sounding", isSounding);
    if (isActive) {
      obj.deg.textContent = degreeForNote(n) || "•";
      obj.lbl.textContent = note(n);
    } else {
      obj.deg.textContent = "";
      obj.lbl.textContent = obj.baseLabel;
    }
  }

  guitarRows.forEach((row, i) => {
    const activeNote = hasMusic ? state.notes[i] : -1;
    const expectedNote = selected ? reference + intervals[i % 3] + 12 * Math.floor(i / 3) : -1;
    const shownNote = activeNote >= 0 ? activeNote : expectedNote;
    const wasActive = row.li.classList.contains("active");
    const isNowActive = activeNote >= 0;
    const noteText = shownNote >= 0 ? note(shownNote) : "—";
    row.noteBadge.textContent = isNowActive ? "▶ " + noteText : noteText;
    row.li.classList.toggle("active", isNowActive);
    if (isNowActive && !wasActive) {
      row.wire.style.animation = "none";
      void row.wire.offsetWidth;
      row.wire.style.animation = "";
    }
  });

  // Triad composition cards with frequency and active status.
  el("composition").textContent = single ? "Nota selecionada (1 voz)" : "Notas da tríade (3 vozes simultâneas)";
  degreeCells.forEach((cell, i) => {
    const n = selected ? root + intervals[i] : -1;
    const isOn = active.has(n) || active.has(n + 12);
    cell.li.hidden = single && i > 0;
    cell.note.textContent = n >= 0 ? (active.size ? note(n) : note(n).replace(/-?\d+$/, "")) : "—";
    cell.hz.textContent = n >= 0 ? `${proto.midiToFreqHz(n).toFixed(1).replace(".", ",")} Hz` : "— Hz";
    cell.stateTag.textContent = isOn ? "✓ Soando" : "Inativa";
    cell.li.classList.toggle("on", isOn);
  });

  syncPadButtons(state, isHardwareLive);

  // Jingle UI: ALWAYS enabled! Controls the real board when connected, or browser synth when offline.
  const canBoardControl = isHardwareLive && (
    activeTransport === "bridge" ||
    (activeTransport === "usb" && Boolean(serialPort && serialPort.writable)) ||
    (activeTransport === "ble" && Boolean(bleCmdChar))
  );
  const boardJingleId = isHardwareLive && typeof rawState.jingle === "number" ? rawState.jingle : -1;
  const boardRepeatOn = isHardwareLive && Boolean(rawState.repeat);
  currentBoardJingle = boardJingleId;

  // Sync dropdown only on real state transitions so heartbeats never fight the user's selection!
  if (!isHardwareLive) {
    lastBoardMode = -1;
    lastSyncedBoardJingle = -1;
  } else {
    if (boardJingleId !== lastSyncedBoardJingle) {
      if (boardJingleId >= 0 && boardJingleId < jingleNames.length) {
        el("jingle-select").value = String(boardJingleId);
      }
      lastSyncedBoardJingle = boardJingleId;
    } else if (boardJingleId < 0 && rawState.mode !== lastBoardMode &&
               rawState.mode >= 0 && rawState.mode < jingleForMode.length) {
      el("jingle-select").value = String(jingleForMode[rawState.mode]);
      lastBoardMode = rawState.mode;
    }
    el("jingle-repeat").checked = boardRepeatOn;
  }

  const targetBadge = el("jingle-target");
  targetBadge.textContent = canBoardControl ? "Na placa" : "No site";
  targetBadge.classList.toggle("active", canBoardControl || localJingle.playing);

  const isPlaying = canBoardControl ? (boardJingleId >= 0) : localJingle.playing;
  const playingSongId = canBoardControl ? boardJingleId : localJingle.song;
  const repeatOn = canBoardControl ? boardRepeatOn : el("jingle-repeat").checked;

  el("jingle-select").disabled = false;
  el("jingle-play").disabled = false;
  el("jingle-repeat").disabled = false;
  el("jingle-play").setAttribute("aria-pressed", String(isPlaying));
  el("jingle-progress-wrap").hidden = !localJingle.playing;
  el("jingle-progress").value = localJingle.playing ? localJingle.progress : 0;

  if (isPlaying) {
    el("jingle-play").textContent = "Parar jingle";
    el("jingle-play").classList.add("playing");
    const title = jingleNames[playingSongId] || "Jingle";
    const where = canBoardControl ? "na placa" : "no site";
    el("jingle-state").textContent = repeatOn ?
      `Tocando ${title} ${where} (repetição ativa)` :
      `Tocando ${title} ${where}`;
  } else {
    el("jingle-play").textContent = "Tocar jingle";
    el("jingle-play").classList.remove("playing");
    const chosenTitle = jingleNames[Number(el("jingle-select").value)] || "jingle";
    const where = canBoardControl ? "na placa" : "direto no navegador";
    el("jingle-state").textContent = repeatOn ?
      `Pronto para tocar ${chosenTitle} ${where} (em loop)` :
      `Pronto para tocar ${chosenTitle} ${where}`;
  }
}

// Offline Practice Pad interactions.
function triggerPractice(doStrum) {
  if (lastLiveState) return;
  stopLocalJingle(true);
  clearPracticeTimers();
  if (practice.chord < 0) {
    practice.active = false;
    practice.notes = [-1, -1, -1, -1, -1, -1];
    stopBrowserAudio();
    draw({ status: "waiting" });
    return;
  }
  const fullNotes = proto.buildChordNotes(practice.chord, Boolean(practice.minor), practice.shift, practice.mode);
  practice.active = true;

  if (practice.mode === 0 && doStrum) {
    practice.notes = [-1, -1, -1, -1, -1, -1];
    draw({ status: "waiting" });
    playBrowserNotes(fullNotes, true, false);
    fullNotes.forEach((n, idx) => {
      const id = setTimeout(() => {
        if (lastLiveState || !practice.active) return;
        practice.notes[idx] = n;
        draw({ status: "waiting" });
      }, idx * 50);
      practice.strumTimers.push(id);
    });
    return;
  }

  practice.notes = fullNotes;
  draw({ status: "waiting" });
  playBrowserNotes(fullNotes, practice.mode === 0, false);
}

document.querySelectorAll("[data-pad-mode]").forEach(btn => {
  btn.addEventListener("click", () => {
    if (lastLiveState) return;
    stopLocalJingle(true);
    practice.mode = Number(btn.dataset.padMode);
    previewGuitar = practice.mode === 0;
    if (practice.chord >= 0) {
      triggerPractice(practice.mode === 0);
    } else {
      draw({ status: "waiting" });
    }
    announceStatus(`Modo ${modes[practice.mode]} selecionado`, false);
  });
});

document.querySelectorAll("[data-chord]").forEach(btn => {
  btn.addEventListener("click", () => {
    if (lastLiveState) return;
    practice.chord = Number(btn.dataset.chord);
    triggerPractice(practice.mode === 0);
  });
});

document.querySelectorAll("[data-var]").forEach(btn => {
  btn.addEventListener("click", () => {
    if (lastLiveState) return;
    stopLocalJingle(true);
    const v = btn.dataset.var;
    practice.minor = v === "minor" ? 1 : 0;
    practice.shift = v === "sharp" ? 1 : v === "flat" ? -1 : 0;
    if (practice.chord >= 0) {
      triggerPractice(practice.mode === 0);
    } else {
      draw({ status: "waiting" });
    }
  });
});

el("pad-strum").addEventListener("click", () => {
  if (lastLiveState) return;
  if (practice.chord < 0) practice.chord = 0;
  practice.mode = 0;
  triggerPractice(true);
});

el("pad-clear").addEventListener("click", () => {
  if (lastLiveState) return;
  stopLocalJingle(false);
  clearPracticeTimers();
  practice.chord = -1;
  practice.active = false;
  practice.notes = [-1, -1, -1, -1, -1, -1];
  stopBrowserAudio();
  draw({ status: "waiting" });
  announceStatus("Som silenciado", false);
});

// Keyboard shortcuts (WCAG 2.1.4: toggleable, ignored inside inputs/selects/buttons).
document.addEventListener("keydown", event => {
  if (!prefs.shortcuts || lastLiveState) return;
  if (event.altKey || event.ctrlKey || event.metaKey) return;
  const tag = event.target && event.target.tagName;
  if (tag === "INPUT" || tag === "SELECT" || tag === "TEXTAREA") return;

  if (event.key >= "1" && event.key <= "7") {
    practice.chord = Number(event.key) - 1;
    triggerPractice(practice.mode === 0);
    return;
  }
  if (event.key === "ArrowUp") {
    event.preventDefault();
    practice.minor = 0;
    practice.shift = 0;
    if (practice.chord >= 0) triggerPractice(practice.mode === 0);
    else draw({ status: "waiting" });
  } else if (event.key === "ArrowDown") {
    event.preventDefault();
    practice.minor = 1;
    practice.shift = 0;
    if (practice.chord >= 0) triggerPractice(practice.mode === 0);
    else draw({ status: "waiting" });
  } else if (event.key === "ArrowLeft") {
    event.preventDefault();
    practice.minor = 0;
    practice.shift = 1;
    if (practice.chord >= 0) triggerPractice(practice.mode === 0);
    else draw({ status: "waiting" });
  } else if (event.key === "ArrowRight") {
    event.preventDefault();
    practice.minor = 0;
    practice.shift = -1;
    if (practice.chord >= 0) triggerPractice(practice.mode === 0);
    else draw({ status: "waiting" });
  } else if (event.key === "m" || event.key === "M") {
    stopLocalJingle(true);
    practice.mode = (practice.mode + 1) % 3;
    previewGuitar = practice.mode === 0;
    if (practice.chord >= 0) triggerPractice(practice.mode === 0);
    else draw({ status: "waiting" });
    announceStatus(`Modo ${modes[practice.mode]} selecionado`, false);
  } else if (event.key === " " && tag !== "BUTTON" && tag !== "SUMMARY") {
    event.preventDefault();
    if (practice.mode === 0) {
      if (practice.chord < 0) practice.chord = 0;
      triggerPractice(true);
    }
  } else if (event.key === "Escape") {
    el("pad-clear").click();
  }
});

// Accessibility preference event listeners.
el("pref-theme").addEventListener("change", e => {
  prefs.theme = e.target.value;
  applyPrefs();
  savePrefs();
  announceStatus(`Tema ${e.target.options[e.target.selectedIndex].text} aplicado`, false);
});

el("pref-scale").addEventListener("change", e => {
  prefs.scale = e.target.value;
  applyPrefs();
  savePrefs();
  announceStatus(`Tamanho do texto alterado para ${e.target.options[e.target.selectedIndex].text}`, false);
});

el("pref-voice").addEventListener("click", () => {
  prefs.voice = !prefs.voice;
  applyPrefs();
  savePrefs();
  if (!prefs.voice && "speechSynthesis" in window) {
    window.speechSynthesis.cancel();
  }
  announceStatus(prefs.voice ? "Voz guia ativada" : "Voz guia desativada", false);
});

el("pref-audio").addEventListener("click", () => {
  prefs.audio = !prefs.audio;
  applyPrefs();
  savePrefs();
  if (prefs.audio) {
    ensureAudioContext();
    if (practice.active) playBrowserNotes(practice.notes, practice.mode === 0, false);
  } else {
    stopBrowserAudio();
  }
  announceStatus(prefs.audio ? "Som no site ativado" : "Som no site desativado", false);
});

el("pref-haptics").addEventListener("click", () => {
  prefs.haptics = !prefs.haptics;
  applyPrefs();
  savePrefs();
  if (prefs.haptics && "vibrate" in navigator) navigator.vibrate(25);
  announceStatus(prefs.haptics ? "Vibração tátil ativada" : "Vibração tátil desativada", false);
});

el("pref-motion").addEventListener("click", () => {
  prefs.reduceMotion = !prefs.reduceMotion;
  applyPrefs();
  savePrefs();
  updateWaveLoop();
  announceStatus(prefs.reduceMotion ? "Movimento reduzido ativado" : "Animações fluidas ativadas", false);
});

el("pref-shortcuts").addEventListener("change", e => {
  prefs.shortcuts = e.target.checked;
  savePrefs();
  announceStatus(prefs.shortcuts ? "Atalhos de teclado ativados" : "Atalhos de teclado desativados", false);
});

el("wave-pause").addEventListener("click", () => {
  prefs.wavePaused = !prefs.wavePaused;
  el("wave-pause").textContent = prefs.wavePaused ? "Retomar onda" : "Pausar onda";
  updateWaveLoop();
  announceStatus(prefs.wavePaused ? "Onda sonora pausada" : "Onda sonora em movimento", false);
});

if (mediaReduced.addEventListener) {
  mediaReduced.addEventListener("change", () => {
    applyPrefs();
    updateWaveLoop();
  });
}

// Local bridge, USB Web Serial, and Web Bluetooth GATT transports.
const isLocalBridge = document.documentElement.hasAttribute("data-local-bridge");

function hasBoardCommandLink() {
  return Boolean(lastLiveState) && (
    activeTransport === "bridge" ||
    (activeTransport === "usb" && Boolean(serialPort && serialPort.writable)) ||
    (activeTransport === "ble" && Boolean(bleCmdChar))
  );
}

async function sendJingleCommand(action, song, repeat) {
  if (activeTransport === "bridge") {
    const res = await fetch("/jingle", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action, song, repeat }),
    });
    if (!res.ok) {
      throw new Error("Bridge jingle command rejected");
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
    if (typeof bleCmdChar.writeValueWithResponse === "function") {
      await bleCmdChar.writeValueWithResponse(bytes);
    } else if (typeof bleCmdChar.writeValueWithoutResponse === "function") {
      await bleCmdChar.writeValueWithoutResponse(bytes);
    } else {
      await bleCmdChar.writeValue(bytes);
    }
  }
}

el("preview-toggle").addEventListener("click", () => {
  previewGuitar = !previewGuitar;
  if (!lastLiveState) {
    stopLocalJingle(true);
    practice.mode = previewGuitar ? 0 : 1;
    setInstrumentView(previewGuitar, false);
    draw({ status: "waiting" });
  }
});

el("jingle-play").addEventListener("click", async () => {
  const song = Number(el("jingle-select").value) || 0;
  const repeat = el("jingle-repeat").checked;
  if (hasBoardCommandLink()) {
    try {
      if (currentBoardJingle >= 0) {
        await sendJingleCommand("stop", -1, repeat);
      } else {
        await sendJingleCommand("play", song, repeat);
      }
    } catch {
      el("jingle-state").textContent = "Falha ao enviar o comando para a placa.";
      announceStatus("Falha ao enviar o comando de jingle para a placa.", true);
    }
    return;
  }

  if (localJingle.playing) {
    stopLocalJingle(false);
    announceStatus("Jingle parado", false);
  } else {
    startLocalJingle(song);
  }
});

el("jingle-select").addEventListener("change", async () => {
  const song = Number(el("jingle-select").value) || 0;
  const repeat = el("jingle-repeat").checked;
  if (hasBoardCommandLink()) {
    if (currentBoardJingle >= 0) {
      // Immediately switch song on the board instead of letting the next heartbeat revert it!
      try {
        await sendJingleCommand("play", song, repeat);
      } catch {
        el("jingle-state").textContent = "Falha ao trocar o jingle na placa.";
      }
    } else if (lastLiveState) {
      draw(lastLiveState);
    }
    return;
  }

  if (localJingle.playing) {
    startLocalJingle(song);
  } else {
    draw({ status: "waiting" });
  }
});

el("jingle-repeat").addEventListener("change", async () => {
  const repeat = el("jingle-repeat").checked;
  localJingle.repeat = repeat;
  if (hasBoardCommandLink()) {
    try {
      await sendJingleCommand("repeat", 0, repeat);
    } catch {
      el("jingle-state").textContent = "Falha ao atualizar a repetição na placa.";
    }
    return;
  }
  draw({ status: "waiting" });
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
    el("status-text").textContent = "Modo prática (use Chrome/Edge para USB ou Bluetooth)";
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
        stopLocalJingle(true);
        stopBrowserAudio();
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
        announceStatus(message, true);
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
        el("status-text").textContent = message;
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
    el("status-text").textContent = message;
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
      el("status-text").textContent = "Procurando SevenChord via Bluetooth...";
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
        stopLocalJingle(true);
        stopBrowserAudio();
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
        announceStatus(message, true);
        cleanupBle(message);
      }
    };
  }

  syncConnectionButtons();
}

loadPrefs();
applyPrefs();
draw({ status: "waiting" });

if (isLocalBridge) {
  activeTransport = "bridge";
  const events = new EventSource("/events");
  events.onmessage = event => draw(JSON.parse(event.data));
  events.onerror = () => draw({ status: "offline" });
} else {
  startBrowserTransports();
}
