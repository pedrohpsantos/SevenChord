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
  - `jingle`: `-1` (parado), `0` (*Noite Feliz* · Modo Nota), `1` (*Desejamos um Feliz Natal* · Modo Acorde) ou `2` (*Bate o Sino* · Modo Violão), `repeat`: `0` ou `1`
- **Comandos (Visor → ESP32):**
  - `~J <0|1|2> <0|1>\n` — inicia o jingle escolhido (`0` Nota, `1` Acorde, `2` Violão) com ou sem repetição em loop
  - `~J -1 <0|1>\n` — interrompe imediatamente com `Note Off` em todos os slots ativos
  - `~R <0|1>\n` — altera a repetição em loop sem reiniciar a melodia

---

## 4. Visualização adaptativa e testes automatizados

- **Modos Acorde (`BUTTON`) e Nota (`NOTE`):** teclado de 38 teclas (`G3..G#6`) com nomeação enarmônica correta por grau (`Fundamental`, `Terça`, `Quinta`). No modo PDM polifônico (`pitch = -1`), todas as **3 teclas da tríade** acendem simultaneamente (sem cursor de arpejo).
- **Modo Palhetada (`STRUM`):** alterna automaticamente para um **Violão de 6 cordas** (6ª a 1ª corda, espessuras graduadas, destaque luminoso e vibração respeitando `prefers-reduced-motion: no-preference`). Quando desconectado, o botão **Prévia: Violão / Teclado** permite inspecionar ambos os modos.
- **Jingles por modo:** o seletor acompanha automaticamente o modo atual da placa (`Nota → Noite Feliz`, `Acorde → Desejamos um Feliz Natal`, `Palhetada → Bate o Sino`) e permite disparar qualquer um dos 3 jingles diretamente do navegador.
- **Testes automatizados:** `web/protocol.js` é validado por `node --test web/protocol.test.js` (localmente e no GitHub Actions), cobrindo quadros de 12/14 campos, rejeição de quadros malformados, codificação `~J 0..2` / `~R` e remontagem de pacotes fragmentados em ATT MTU 20.
