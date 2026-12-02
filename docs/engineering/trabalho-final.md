# Trabalho Final 2026/2 · SevenChord

**Enquadramento:** **Categoria B** (interação em tempo real com processamento embarcado), aceita pelo professor em 01/12/2026 conforme confirmação do grupo. O SevenChord reproduz parcialmente o instrumento comercial InstaChord+ IC-31 em uma ESP32 DevKit V1 com ESP-IDF v5.5.6, FreeRTOS SMP e NimBLE.

**Base musical, áudio simultâneo e conectividade:** configuração de notas e acordes de 6 cordas em duas oitavas de `45cebc45db6082cfb9c796d4cae73fd35f9f9261`, agora com **acordes simultâneos polifônicos (6 vozes em tempo real)** no **GPIO 33 (`D33`)** via modulador de silício **I2S0 Sigma-Delta PDM TX (16 bits @ 32 kHz → 4,096 MHz)** com entonação harmônica justa (`5:4`/`6:5`/`3:2`), perfil dedicado para **alto-falante de 8 Ω** (`profiles/sdkconfig.speaker`), **Visor Web ao vivo** ([`web/`](../../web/) / [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/)) conectável tanto por **USB (Web Serial)** quanto por **Bluetooth (Web Bluetooth)** com **Violão de 6 cordas** no modo Palhetada e controle bidirecional do jingle ***Noite Feliz*** (tocar, parar e repetir em loop).

## Matriz de escopo e evidência (7 critérios · 10,0 pontos)

| Critério do enunciado | Implementação e contribuição do grupo | Estado da evidência |
| --- | --- | --- |
| Reprodução parcial do produto (1,0) | Sete teclas escolhem a fundamental (C, D, E, F, G, A, B). O joystick escolhe a variação (maior, menor, sustenido, bemol), alterna modos (`BUTTON`, `NOTE`, `STRUM`) e executa a palhetada de 6 cordas com *velocity* dinâmico. Dois botões ajustam o volume (CC 7) com teto configurável. O Visor Web (USB + Bluetooth) substitui o display integrado, exibindo teclado ou violão de 6 cordas. | Modos, direções, palhetada, volume, buzzer e `pc-synth` validados na bancada (avaliação de ouvido do usuário em 2026-11-27, ver [bancada](bench-validation.md)). Acordes simultâneos PDM em `D33` e perfil `speaker` prontos para conferência de ouvido na placa. |
| Entradas e saídas (1,5) | Entradas físicas: 7 teclas + 2 botões de volume + botão do joystick (GPIO com pull-up e ISR/debounce) e joystick analógico de 2 eixos (ADC1). Saídas físicas e digitais: áudio polifônico simultâneo em **GPIO 33 (`D33`)** via I2S0 PDM (buzzer passivo ou alto-falante de 8 Ω + amplificador, ver [audio.md](audio.md)), BLE MIDI, serviço GATT do Visor Web, espelho serial `~M` e telemetria `~V1`. IMU (MPU-6050) e sensor de impacto são opcionais e desligados por padrão. | Montagem real fotografada abaixo; pinagem confirmada em [hardware-assumptions.md](hardware-assumptions.md). Categoria B aceita pelo professor em 01/12/2026. |
| Profundidade (3,0) | Núcleo musical próprio em C11 (`components/sevenchord_core/`, sem dependências de hardware): filtro IIR inteiro, zona morta, 6 zonas de palhetada com histerese, rearme e velocidade → *velocity* (`sc_strum`); seletor de eixo e direção com histerese (`sc_xsel`, `sc_dir`); máquina de modos e formação de acordes de 6 cordas (`sevenchord_core`, `sc_engine`); sintetizador polifônico PCM de 6 vozes com tabela de onda, entonação justa, envelopes e limitador suave (`sc_mix`); arpejador legado (`sc_arp`); fila MIDI com cancelamento, fusão e reserva (`sc_txq`); relógio musical e parser `~J`/`~R` para *Noite Feliz* (`sc_jingle`). | Cobertura do núcleo **≥ 98 % das linhas e ≥ 95 % dos ramos**, ASan + UBSan, `clang-tidy`, 10 suítes unitárias em [`tests/host/`](../../tests/host/), pytest em [`tests/tools/`](../../tests/tools/) e `node --test web/protocol.test.js`. |
| Robustez (1,5) | Zero notas presas: `sc_txq` nunca descarta `Note Off` (reserva de 16 posições e descarte seletivo de `Note On`); timeout de segurança por nota (10 s em `BUTTON`/`NOTE`, 800 ms em `STRUM`); `All Notes Off` (CC 123), `Program Change` e `CC 7` na reconexão; estacionamento do pino `D33` em `0 V` no silêncio (zero DC em repouso); interrupção imediata de jingles ao tocar qualquer tecla; brown-out e watchdogs mantidos ligados. | Testes de congestionamento, 300.000 eventos aleatórios (`test_engine.c`), testes espectrais Goertzel (`test_mix.c`), saturação de ADC (`test_strum.c`), oráculo QEMU (`tools/sim_check.py`) com 0 notas presas e `overflow=0` em bancada. |
| ESP-IDF e FreeRTOS (1,5) | ESP32 DevKit V1 (ESP32-D0WD-V3 rev v3.1, 4 MB Flash, CP2102), ESP-IDF v5.5.6, C11, FreeRTOS SMP (sensores e `audio_pdm` fixados no núcleo 1, NimBLE no núcleo 0, `chord_engine` como único escritor do estado musical via `QueueSet`, `sc_audio_pdm` como único dono do I2S0/D33 com mutex), NimBLE e `espressif/ble_midi` 0.1.0~2 com dois serviços GATT registrados no firmware. ISR (`IRAM_ATTR`) apenas notifica. | Código, `dependencies.lock`, tabela completa de tarefas/prioridades/filas em [architecture.md](architecture.md), 6 perfis compilados no CI (0 avisos) e comandos reproduzíveis em [DEVELOPMENT.md](../../DEVELOPMENT.md). |
| Comunicação sem fio (1,0) | BLE periférico NimBLE (`SevenChord`) com dois serviços GATT: **BLE MIDI** (`03b80e5a-...`) e **Live View Web Bluetooth** (`7c0d0001-...`, telemetria `~V1` fragmentada por MTU + comandos `~J`/`~R`). A assinatura do Visor Web via Bluetooth **não** silencia o áudio local; apenas um sintetizador BLE MIDI silencia o áudio local. Na queda de enlace, o motor encerra notas antigas e mantém operação local. | Tráfego BLE MIDI real verificado com Android + nRF Connect em [bench-validation.md](bench-validation.md), queda/reconexão no QEMU (`sc_sim.c`, passo 7) e protocolo Web Bluetooth testado em `web/protocol.test.js`. Windows (MediaTek MT7921) não completou pareamento BLE no notebook de bancada; Android conecta normalmente. |
| Documentação e vídeo (0,5) | Estudo acadêmico do Trabalho 2 no [`README.md`](../../README.md), arquitetura, guia de áudio/amplificador ([audio.md](audio.md)), guia do site USB+BLE ([site.md](site.md)), pinagem, foto real da montagem, validação de bancada, governança (CI, templates, SECURITY, THIRD_PARTY) e roteiro de vídeo abaixo. | Documentação completa, links internos checados no CI e alinhada ao firmware entregue. Falta apenas anexar o link/arquivo da gravação final do grupo (até 15 min) com esta revisão. |

## Montagem e arquitetura implementada

![ESP32 DevKit na protoboard com teclas e buzzer passivo no D33](evidencias/montagem-devkit.jpg)

A montagem utiliza a ESP32 DevKit V1 alimentada pela porta USB-C, o joystick alimentado em **3,3 V** (nunca 5 V, respeitando a faixa do ADC1) e o buzzer passivo (ou alto-falante de 8 Ω via amplificador PAM8403, ver [audio.md](audio.md)) conectado ao **GPIO 33 (`D33`)** e **`GND`**. Detalhes de pinagem em [hardware-assumptions.md](hardware-assumptions.md).

```text
Teclas C D E F G A B  → GPIO 13 14 4 16 17 18 19 → scan_buttons (ISR + debounce) → q_button (16)
Volume −/+ e clique   → GPIO 23/27 e 25          → scan_buttons                  → q_button (16)
Joystick X/Y          → ADC1 GPIO 34/35          → strum (1 kHz, IIR + histerese)→ q_gesture (32)
BLE link (NimBLE)     → GATT CCCD MIDI           → sevenchord_ble                → q_link (4)
Visor Web (USB / BLE) → stdin / GATT CMD         → live_view / sevenchord_ble    → q_jingle (4)

q_button + q_gesture + q_link + q_jingle → chord_engine (6 cordas, modos, timeout, sc_jingle)
                                            ├→ sc_txq (64, reserva 16) → midi_tx
                                            │    ├→ BLE MIDI (NimBLE, quando conectado)
                                            │    ├→ sc_mix (6 vozes simultâneas) → audio_pdm (I2S0 PDM em D33)
                                            │    └→ espelho serial ~M → PC Synth (dev.ps1 pc-synth)
                                            ├→ EventGroup → feedback (bipes de boot/modo/volume/link) → audio_pdm
                                            └→ sc_live_view (~V1) → USB serial + BLE GATT View → Visor Web (web/)
```

## Como reproduzir e gravar

No PowerShell 7 (Windows, com ESP-IDF v5.5.6 instalado conforme [DEVELOPMENT.md](../../DEVELOPMENT.md)):

```powershell
.\scripts\dev.ps1 verify                    # testes de host, ASan+UBSan, pytest, lint e cobertura do núcleo
node --test web/protocol.test.js            # testes unitários do protocolo do visor (USB + Web Bluetooth)
.\scripts\dev.ps1 build                     # compila o firmware padrão (PDM polifônico em D33 + BLE + Visor)
.\scripts\dev.ps1 speaker-build             # compila o perfil alto-falante 8 Ω (PDM boost + oitava 0)
.\scripts\dev.ps1 sim-build                 # compila o perfil QEMU
.\scripts\dev.ps1 sim                       # roda o simulador QEMU e valida 0 notas presas / 0 erros
.\scripts\dev.ps1 chip-info -Port COM3      # confere chip e Flash (somente leitura)
.\scripts\dev.ps1 flash -Port COM3          # grava o firmware padrão (ou speaker-flash para alto-falante 8 Ω)
```

Para abrir o **Visor ao vivo**:
- **Navegador (USB ou Bluetooth):** abra [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/) no Chrome/Edge e clique em **Conectar USB** (desktop) ou **Conectar Bluetooth** (Android / PC com BLE compatível).
- **Localmente:** rode `.\scripts\dev.ps1 live-view -Port COM3` e acesse `http://127.0.0.1:8765`.
- **Sintetizador no Windows pelo cabo:** `.\scripts\dev.ps1 pc-synth -Port COM3 -Seconds 600` (não abrir junto com o visor na mesma COM).

## Sete cenários reproduzíveis

| Caso e entrada | Procedimento e resultado esperado | Evidência |
| --- | --- | --- |
| 1 · Acordes simultâneos de 6 cordas e variações | No modo `BUTTON`, segurar cada tecla (C..B) e mover o joystick (cima = maior, baixo = menor, esquerda = sustenido, direita = bemol). O motor emite as 6 cordas e o sintetizador `sc_mix` + I2S0 PDM soa **todas as notas do acorde simultaneamente** em `D33` com entonação justa. | `test_core.c`, `test_dir.c`, `test_engine.c`, `test_mix.c` (Goertzel comprova C5+E5+G5 e C5+Eb5+G5 simultâneos). |
| 2 · Palhetada dinâmica (`STRUM`) | Clique longo no botão do joystick (≥ 700 ms, 3 bipes) e varredura do eixo Y do centro aos extremos. Emite as 6 cordas na ordem correta com *velocity* proporcional à velocidade e sustenta até 6 vozes simultâneas sem disparos falsos. | `test_strum.c`, `test_mix.c` (6 vozes + limitador suave), passo 2 do `sc_sim.c`. |
| 3 · Nota individual e volume | Clique curto (`NOTE`, 2 bipes) toca apenas a nota-raiz. Botões `−` e `+` variam CC 7 (passo 8), atuando diretamente no ganho de `sc_mix` com bipe agudo/grave/duplo no limite. | `test_engine.c`, `test_mix.c`, validado em bancada (2026-11-27). |
| 4 · Falha de entrada e timeout | Segurar Sol além de `SEVENCHORD_NOTE_TIMEOUT_MS` ou injetar leitura ADC `65535`. O motor libera automaticamente todas as notas no timeout e satura o ADC em 12 bits sem *wrap*. | `test_engine.c`, `test_strum.c`, passo 6 do `sc_sim.c`. |
| 5 · Perda e retomada de enlace BLE | Derrubar o enlace com acorde soando, tocar localmente durante a queda e reconectar. Na queda o motor encerra as notas antigas e mantém operação local; na reconexão envia CC 123, Program Change e CC 7. | Passo 7 do `sc_sim.c` + `tools/sim_check.py`; sessão BLE Android com nRF Connect em [bench-validation.md](bench-validation.md). |
| 6 · Sobrecarga e reinício | Injetar rajadas de palhetadas e teclas com queda de enlace; saturar `sc_txq`. `Note Off` nunca é descartado, `overflow = 0` e o sistema encerra com 0 notas ativas. | `test_midi.c`, tempestade de 300.000 eventos em `test_engine.c`, passos 9–10 do `sc_sim.c`. |
| 7 · Jingle *Noite Feliz* e Visor Web (USB + BLE) | Conectar por USB ou Bluetooth no site, acionar *Noite Feliz* com ou sem **Repetir em loop**, interromper com tecla ou **Parar**, e alternar para modo Palhetada conferindo o **Violão de 6 cordas**. | `test_jingle.c`, `tests/tools/test_live_view.py`, `web/protocol.test.js`. |

## Métricas reais e limites declarados

1. **Função principal (acordes simultâneos):** `test_triads`, `test_engine` e `test_mix` verificam 7 de 7 acordes maiores/menores/sustenidos/bemóis (6 cordas em 2 oitavas) com síntese simultânea verificada espectralmente (Goertzel) e cobertura do núcleo ≥ 98 % linhas / ≥ 95 % ramos.
2. **Robustez (fila e notas presas):** tempestade determinística de 300.000 eventos com zero notas presas em host; simulação QEMU (`tools/sim_check.py`) com 0 notas presas e 0 erros; sessões de bancada com `overflow = 0` (169 ciclos) e 560 mensagens MIDI no `pc-synth` em 120 s com 0 linhas malformadas.
3. **Latência e estabilidade:** latência **interna** medida na bancada de **2,954 ms** em média e **41,015 ms** de máximo em 3.317 eventos. Maior trecho contínuo com BLE na USB do notebook: **15,1 minutos** (reinícios por *brown-out*; o detector permanece ligado).
4. **Itens honestamente registrados como Não medido:** latência externa ponta a ponta até o som (exige osciloscópio/analisador lógico; pino `SEVENCHORD_DEBUG_LATENCY_PIN` disponível no GPIO 32), teste contínuo de 30 minutos em fonte externa estável, nível de pressão sonora em dB SPL, teste em placa com alto-falante 8 Ω + PAM8403 e sensores opcionais (impacto/MPU-6050).

## Roteiro para a filmagem do grupo (10 a 12 minutos)

1. **0–2 min (Hardware e boot):** mostrar a ESP32 DevKit V1, as 7 teclas, botões `−`/`+`, joystick (3,3 V) e saída de áudio em `D33` (buzzer ou falante 8 Ω + PAM8403). Ligar na USB e mostrar o toque de boot (`Dó5-Mi5-Sol5-Dó6`).
2. **2–5 min (Acordes simultâneos, modos e Visor Web):** abrir [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/), conectar por **USB** (ou **Bluetooth** no Android) e demonstrar: (a) modo `BUTTON` com acordes **simultâneos** (maior, menor, ♯, ♭) nas 7 teclas; (b) clique curto para `NOTE`; (c) botões de volume `−`/`+`; (d) clique longo para `STRUM` (palhetada), mostrando o **Violão de 6 cordas** vibrando em tempo real.
3. **5–7 min (Jingle *Noite Feliz* e PC Synth):** iniciar *Noite Feliz* pelo site, ativar **Repetir em loop** e interromper imediatamente com uma tecla. Opcionalmente demonstrar `dev.ps1 pc-synth` no Windows.
4. **7–10 min (Comunicação BLE e tolerância a falha no Android):** conectar ao `SevenChord` via Web Bluetooth no Chrome do Android (mostrando o site sem fio + som na placa) ou via **nRF Connect for Mobile** na característica BLE MIDI (`7772e5db-...`), desconectar tocando localmente e reconectar (ressincronização com CC 123).
5. **10–12 min (Verificação automatizada, CI e limites):** exibir `.\scripts\dev.ps1 verify`, `node --test web/protocol.test.js`, `.\scripts\dev.ps1 sim` (QEMU) e o pipeline verde no GitHub Actions, encerrando com as limitações medidas e itens fora de escopo.
