# Visor Web ao Vivo (`web/`) — USB e Bluetooth no Navegador

O visor web substitui o display OLED ausente na montagem de bancada. É uma aplicação estática pura em [`web/`](../../web/) (HTML + CSS + JS sem *bundler* e sem dependências externas), hospedada em **[https://sevenchord-visor.vercel.app/](https://sevenchord-visor.vercel.app/)** e também executável localmente via `.\scripts\dev.ps1 live-view -Port COM3`.

---

## 1. Modos de conexão suportados

| Transporte | Onde funciona | Como conectar | Controle bidirecional (`Noite Feliz`) | Áudio local em `D33` |
| --- | --- | --- | --- | --- |
| **USB (Web Serial)** | Chrome / Edge no Windows, macOS, Linux | Botão **Conectar USB** (CP2102 `10C4:EA60` / CH340 `1A86:7523`, 115200 baud, DTR/RTS desligados para não resetar a placa) | Sim (`~J` / `~R`) | Continua ativo |
| **Bluetooth (Web Bluetooth)** | Chrome no Android, macOS, Linux e Windows (com adaptador BLE compatível) | Botão **Conectar Bluetooth** → seleciona **SevenChord** | Sim (`~J` / `~R`) | **Continua ativo** (somente a assinatura BLE MIDI silencia o áudio local) |
| **Ponte local (`dev.ps1 live-view`)** | Qualquer navegador em `http://127.0.0.1:8765` | `.\scripts\dev.ps1 live-view -Port COM3` (SSE `/events` + `POST /jingle`) | Sim | Continua ativo |

> **Nota sobre Bluetooth no Windows (bancada):** o adaptador MediaTek MT7921 do notebook de desenvolvimento não completou pareamento BLE com a ESP32 em testes anteriores (`bench-validation.md`). Em celulares Android (Chrome) ou PCs com outro adaptador BLE, o botão **Conectar Bluetooth** opera normalmente; no notebook da bancada, **Conectar USB** está sempre disponível lado a lado.

---

## 2. Serviço GATT BLE do Visor (`main/sevenchord_ble.c`)

Além do serviço padrão **BLE MIDI** (`03b80e5a-ede8-4b33-a751-6ce34ec4c700`), o firmware registra um segundo serviço GATT dedicado ao Visor Web quando `CONFIG_SEVENCHORD_LIVE_VIEW=y`:

| Atributo | UUID (128 bits) | Propriedades | Conteúdo |
| --- | --- | --- | --- |
| **SevenChord Live View Service** | `7c0d0001-3800-4f53-8e00-736576656e63` | Serviço primário | Descoberto via `optionalServices` no Web Bluetooth |
| **State Characteristic** | `7c0d0002-3800-4f53-8e00-736576656e63` | `Read`, `Notify` | Quadro UTF-8 `~V1 ... \n` (fragmentado automaticamente conforme o ATT MTU negociado) |
| **Command Characteristic** | `7c0d0003-3800-4f53-8e00-736576656e63` | `Write`, `Write Without Response` | Comandos UTF-8 `~J <song> <repeat>\n` e `~R <repeat>\n`, validados por `sc_jingle_parse_cmd()` |

### Separação entre Visor BLE e BLE MIDI

Na tabela de eventos GATT (`main/sevenchord_ble.c`), apenas o CCCD da característica **BLE MIDI** (`7772e5db-3868-4112-a1a9-f2669d106bf3`) aciona `sc_app_post_midi_link(true)` e silencia o áudio local (`CONFIG_SEVENCHORD_BUZZER_MUTE_WHEN_LINKED`). Assinar notificações da característica do **Visor** (`7c0d0002-...`) **não** silencia o buzzer nem o alto-falante — assim o usuário vê os acordes/violão no navegador enquanto ouve o instrumento na placa.

---

## 3. Protocolo de telemetria e comandos (`web/protocol.js`)

O mesmo formato textual trafega na USB serial (`stdout`/`stdin`), na ponte local (`tools/live_view.py`) e nas características GATT BLE:

- **Telemetria (ESP32 → Visor, a cada mudança ou heartbeat de 500 ms):**
  ```text
  ~V1 <mode> <chord> <shift> <minor> <pitch> <n0> <n1> <n2> <n3> <n4> <n5> <jingle> <repeat>
  ```
  - `mode`: `0` = Palhetada (ativa o **Violão de 6 cordas**), `1` = Acorde (`BUTTON`), `2` = Nota (`NOTE`)
  - `chord`: `-1` (nenhum) ou `0..6` (`C..B`), `shift`: `-1`/`0`/`+1`, `minor`: `0`/`1`
  - `pitch`: nota destacada (`-1` ou `0..127`), `n0..n5`: 6 cordas ativas (`-1` ou `0..127`)
  - `jingle`: `-1` (parado), `0` (*Noite Feliz* · Modo Nota), `1` (*All I Want for Christmas Is You* · Modo Acorde) ou `2` (*Last Christmas* · Modo Violão), `repeat`: `0` ou `1`
- **Comandos (Visor → ESP32):**
  - `~J <0|1|2> <0|1>\n` — inicia o jingle escolhido (`0` Nota, `1` Acorde, `2` Violão) com ou sem repetição em loop
  - `~J -1 <0|1>\n` — interrompe imediatamente com `Note Off` em todos os slots ativos
  - `~R <0|1>\n` — altera a repetição em loop sem reiniciar a melodia

---

## 4. Acessibilidade universal (WCAG 2.2 AA/AAA), visualizações e testes automatizados

- **Navegação e leitores de tela (cegos / baixa visão):** *skip link* no topo para `<h1 tabindex="-1">`, landmarks semânticos (`<header>`, `<main>`, `<footer>`), anunciador `aria-live="polite"` com *debounce* (180 ms) e botão **Voz guia** (`speechSynthesis` em `pt-BR`) que narra acorde, notas e tecla física sem enfileirar falas.
- **Recursos visuais e táteis (surdos / baixa audição):** **Onda sonora visual** em tempo real (`<canvas>` com botão **Pausar onda**, WCAG 2.2.2) sintetizando a forma de onda composta das frequências ativas, cartão **Como tocar na placa** (tecla `1..7` + bússola visual do joystick `↑↓←→`) e **Vibração tátil** opcional (`navigator.vibrate`) em dispositivos móveis.
- **Daltônicos, alto contraste e ampliação:** zero dependência exclusiva de cor (WCAG 1.4.1 — teclas ativas exibem selo de grau **`1`, `3`, `5`** e nome da nota; conexões usam ícones geométricos `●`/`◌`/`✕`; cartões da tríade exibem frequência em `Hz` e selo `✓ Soando`), paleta segura para daltonismo, **Tema Claro / Escuro / Alto Contraste AAA (≥ 7:1)**, suporte a `color-scheme` e `@media (forced-colors: active)`, além de ampliação de texto (`100 %`, `125 %`, `150 %`).
- **Bancada interativa, jingles no navegador e responsividade (`320 px` a desktop):** 7 botões de acorde (`1 Dó` a `7 Si`), variações e seletor de modo operáveis por toque, mouse ou atalhos desligáveis (`1`–`7`, setas, `M`, `Espaço`, `Esc` — WCAG 2.1.4), posicionados lado a lado com o painel de **Jingles Natalinos** em telas largas e empilhados sem *overflow* horizontal em tablets e celulares (`320 px`+). Os três jingles (*Noite Feliz*, *All I Want for Christmas Is You* e *Last Christmas*) tocam diretamente no site via sintetizador acústico de cordas dedilhadas em Web Audio (com filtro dinâmico, transiente de dedilhado, ressonância de caixa acústica e *crossfade* suave entre acordes) mesmo sem a placa conectada, e controlam a placa via USB ou Web Bluetooth (`writeValueWithResponse`) quando conectados. Transições entre Teclado e Violão usam a **View Transitions API** com respeito estrito a `prefers-reduced-motion` e controle manual **Reduzir movimento**.
- **Testes automatizados:** `web/protocol.js` é validado por `node --test web/protocol.test.js` (localmente e no GitHub Actions), cobrindo quadros de 12/14 campos, rejeição de quadros malformados, codificação `~J 0..2` / `~R`, remontagem de pacotes fragmentados em ATT MTU 20, cálculo 12-TET (`midiToFreqHz`), geração de notas por modo (`buildChordNotes`), mapa físico (`describePhysicalGesture`), narração (`buildSpeechAnnouncement`) e partituras dos 3 jingles (`evalJingleFrame`).
