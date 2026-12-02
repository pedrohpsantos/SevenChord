# SevenChord — instruções permanentes

## Contexto
Reprodução simplificada do instrumento InstaChord+ IC-31 em uma ESP32, para a
disciplina Fundamentos de Sistemas Embarcados. A referência funcional e
acadêmica é `README.md`, `trabalho.md` e `Lista_de_Sensores.md` (não alterar
sem pedido explícito). A pinagem e a arquitetura de tarefas do README eram
**propostas**; o que foi implementado e onde diverge está em
`docs/engineering/architecture.md`.

## Estado
Firmware do instrumento implementado e verificado em PC (testes de host) e no
simulador QEMU. **Validado em placa parcialmente** (sessão de 2026-11-26, placa nua
e celular Android com nRF Connect): boot, anúncio BLE, enlace BLE MIDI (Read,
notificações, Note On/Off, CC 7, Program Change, CC 123), fila e motor sob roteiro
de bancada, pilhas e latência **interna**. Montagem com teclas, joystick e buzzer feita depois: 7 teclas de acorde, botão e
eixos do joystick OK (centro Y ≈ 1835 fixado no `sdkconfig.defaults`); "−" e "+" (GPIO 23 e 27) funcionam depois que o usuário corrigiu a ligação (3 apertos limpos de cada, 2026-11-27); o **PC (Windows) não conecta por Bluetooth** (o celular sim).
Buzzer (GPIO 33, não 26; duty de 8 %, oitava +1): toque de boot e palhetada **ouvidos e aprovados pelo usuário** em 2026-11-27. Espelho serial + `dev.ps1 pc-synth`: **560 mensagens MIDI tocadas no sintetizador do Windows em 120 s, 0 linhas malformadas; o usuário ouviu as cordas "muito bem", sem nota presa** (2026-11-27). **Não validado/medido**: palhetada completa, latência externa, opcionais (sensor de impacto, MPU-6050), som em app
sintetizador e PC/iOS/macOS. O teste de **30 min contínuos não foi atingido**: a
placa reiniciou por brown-out na alimentação USB do notebook (maior trecho contínuo
15,1 min); o detector de brown-out continua ligado. Resultados e lacunas em
`docs/engineering/bench-validation.md`, com tabelas em branco onde nada foi medido:
**nunca preencha medições que não foram feitas**.

**Modos de jogo (2026-11-27, o usuário testou modos, direções, palhetada e volume e relatou "funcionando perfeitamente"; avaliação de ouvido, sem medidas):** modo inicial BUTTON (segurar a tecla soa o acorde; a direção do joystick escolhe normal/menor/sustenido/bemol), clique curto alterna acorde ↔ nota seca, clique longo entra e sai da palhetada (detalhes em `docs/engineering/architecture.md`). Volume com teto de 112 e bipes de feedback no buzzer. **Áudio simultâneo polifônico em D33 + perfil alto-falante + Visor Web USB/Bluetooth (2026-12-02):** o firmware padrão usa `sc_mix` + `sc_audio_pdm` (I2S0 PDM TX, 6 vozes simultâneas no GPIO 33) e expõe o serviço GATT do visor ao vivo (`7c0d0001-...`) ao lado do BLE MIDI; o perfil de alto-falante de 8 Ω fica em `profiles/sdkconfig.speaker` (`dev.ps1 speaker-build/speaker-flash`). O estado consolidado e o que sobra estão em `docs/engineering/next-steps.md`.

## Stack
- ESP-IDF **v5.5.6** (nativo, não Arduino), target `esp32`. Placa: ESP32 DevKit V1 (DOIT, 30 pinos, USB-C, ESP-WROOM-32): ESP32-D0WD-V3 rev v3.1, Flash de 4 MB, ponte CP2102 (porta COM3 neste notebook).
- C11, CMake, FreeRTOS (SMP), NimBLE.
- BLE MIDI via `espressif/ble_midi` **0.1.0~2** (pré-1.0; versão exata em `main/idf_component.yml`, resolução em `dependencies.lock`). Esta versão não tem `esp_ble_midi_svc_init()`: o serviço GATT é registrado em `main/sevenchord_ble.c` com `esp_ble_conn_add_svc()`.
- Testes de host: CMake + CTest, sem frameworks externos. Simulação: QEMU da Espressif (`qemu-xtensa`).

## Estrutura
- `components/sevenchord_core/` — lógica pura, **sem** ESP-IDF, FreeRTOS, GPIO, ADC ou BLE: acordes, cordas e curva acústica (`sevenchord_core`), sintetizador polifônico PCM de 6 vozes (`sc_mix`), palhetada (`sc_strum`), seletor de eixo (`sc_xsel`) e direção do joystick (`sc_dir`), motor de acordes (`sc_engine`), mensagens MIDI e fila de transmissão (`sc_midi`), arpejador legado (`sc_arp`), jingle *Noite Feliz* e parser USB/BLE (`sc_jingle`), debounce (`sc_debounce`), hit (`sc_hit`).
- `main/` — tarefas e drivers: `sc_buttons`, `sc_strum_task`, `sc_engine_task`, `sc_midi_tx`, `sc_audio_pdm` (I2S0 PDM TX polifônico em D33, padrão), `sc_buzzer` (LEDC legado / QEMU), `sc_feedback`, `sc_live_view`, `sc_hit_task` (opcional), `sevenchord_ble` (BLE MIDI + GATT Live View), `sc_sim` (só no QEMU); `sc_config.h` (prioridades, núcleos, pilhas) e `Kconfig.projbuild` (pinos, calibração, recursos).
- `web/` — visor web ao vivo (`index.html`, `view.css`, `protocol.js`, `protocol.test.js`, `view.js`), compatível com Web Serial, Web Bluetooth (`https://sevenchord-visor.vercel.app/`) e `tools/live_view.py` (`dev.ps1 live-view`), com visualização de Violão (Palhetada) e controle/loop de *Noite Feliz*.
- `tests/host/` — testes do core executados no PC.
- `sdkconfig.defaults` (padrão, na raiz) e `profiles/sdkconfig.{speaker,qemu,bench,hw,cable}` (perfis especializados).
- `tests/tools/` — testes em Python das ferramentas e do oráculo da simulação (`tools/sim_check.py`).
- `.github/workflows/{ci,release}.yml` e `.gitlab-ci.yml` (CI), `.clang-format`, `.clang-tidy`, `pyproject.toml`, `requirements-dev.txt`, `.githooks/`, `CONTRIBUTING.md`, `SECURITY.md`, `CODE_OF_CONDUCT.md`, `SUPPORT.md`, `THIRD_PARTY.md`, `CHANGELOG.md`.
- `tools/` — captura serial com limite de tempo, monitores BLE MIDI, ponte local do visor e `serial_midi_synth.py` (som no PC pelo cabo; `dev.ps1 pc-synth`). Pendências para uma pessoa: `docs/engineering/checklist-usuario.md`.
- `scripts/dev.ps1` — tarefas comuns. `docs/engineering/` — arquitetura, áudio/amplificador, site, hardware, validação de bancada, Trabalho Final, próximos passos; `docs/imagens/` — imagens acadêmicas do estudo.

## Restrições (não violar)
- A saída de áudio local permanece em **GPIO 33 (`D33` ↔ `GND`)** (GPIO 26 está ocupado pelo botão `+`). O backend padrão usa I2S0 PDM TX polifônico (`sc_audio_pdm.c`), estacionando o pino em `0 V` no silêncio; o fallback LEDC e o simulador QEMU continuam suportados via `sc_buzzer.c`.
- Sem display e sem LEDs na arquitetura principal; retorno ao usuário pelo buzzer passivo.
- Sensor de impacto e IMU são opcionais, desligados por padrão e não validados; não presumir que existam. O IMU assumido é o MPU-6050 (escolha do grupo, não confirmada no kit).
- Sem USB-MIDI: a ESP32 clássica não tem USB nativo.
- Não ativar Secure Boot nem Flash Encryption; não gravar eFuses; não usar `idf.py erase-flash` sem pedido explícito. Brown-out e watchdogs ficam ligados.
- Antes de gravar em uma placa nova ou diferente, rodar `.\scripts\dev.ps1 chip-info -Port COMx` (somente leitura) para confirmar chip e Flash; só então `flash`.
- ISR: `IRAM_ATTR`, só `xTaskNotifyFromISR`/`xQueueSendFromISR`; nada de ADC, I2C, BLE, fila bloqueante nem `ESP_LOG*` dentro de ISR.
- Zero notas presas: Note Off nunca é descartado (só Note On pode cair, ver `sc_txq`), há timeout por nota e All Notes Off (CC 123) na reconexão.
- Funcionalidades do IC-31 comercial não são funcionalidades já existentes do SevenChord.
- `CONFIG_SEVENCHORD_BLE_SELFTEST` é um diagnóstico de bancada, desligado por padrão. `SEVENCHORD_BENCH_SCRIPT` também (não inicia teclas, joystick nem hit).
- Nunca rode `idf.py monitor` nem `dev.ps1 monitor` sem limite de tempo; use `dev.ps1 log -Seconds N`.
- Não desligue o detector de brown-out para "resolver" resets: corrija a alimentação.

## Convenções de código
- C11, avisos habilitados (`-Wall -Wextra`; host com `-Wpedantic -Werror`).
- Prefixo `sc_` nas funções e tipos do core. Interfaces pequenas, contratos documentados no cabeçalho.
- Verificar todo retorno `esp_err_t`; nunca engolir erro. Falha de periférico opcional é registrada e não derruba o resto.
- Sem prints de depuração, código morto ou TODOs em código entregue.
- `REQUIRES` do `main` não pode depender do Kconfig (avaliado antes do sdkconfig); só `SRCS` pode.

## Comandos (PowerShell 7, Windows)
```powershell
.\scripts\dev.ps1 check                  # versões
.\scripts\dev.ps1 test                   # testes de host (CTest)
.\scripts\dev.ps1 build                  # firmware esp32
.\scripts\dev.ps1 sim-build              # perfil QEMU
.\scripts\dev.ps1 sim                    # roda o QEMU e confere o fluxo MIDI (notas presas, queda, erros)
.\scripts\dev.ps1 all                    # check + test + build
.\scripts\dev.ps1 chip-info -Port COM3   # somente leitura
.\scripts\dev.ps1 flash -Port COM3       # grava (sem apagar a Flash inteira)
.\scripts\dev.ps1 speaker-build / speaker-flash -Port COM3 # perfil alto-falante 8 Ω em D33 (boost + oitava 0)
.\scripts\dev.ps1 bench-build / bench-flash -Port COM3   # perfil de bancada (regrave a produção ao terminar)
.\scripts\dev.ps1 cable-build / cable-flash -Port COM3   # só-cabo: sem BLE, o PC toca por .\scripts\dev.ps1 pc-synth -Port COM3
.\scripts\dev.ps1 hw-build / hw-flash -Port COM3         # drivers reais com o log de entrada (calibração)
.\scripts\dev.ps1 verify                                  # testes de host, sanitizers, cobertura, lint e testes das ferramentas (o que o CI roda)
.\scripts\dev.ps1 live-view -Port COM3                    # visor web local em http://127.0.0.1:8765
.\scripts\dev.ps1 format                                  # corrige a formatação (clang-format e ruff)
.\scripts\dev.ps1 log -Port COM3 -Seconds 120 [-Reset]   # captura serial com limite de tempo
```
Mais detalhes e problemas comuns: `DEVELOPMENT.md`. O `dev.ps1` precisa ser chamado pelo PowerShell (não pelo Git Bash).

## Regras para novas funcionalidades
1. Lógica sem dependência de hardware entra em `sevenchord_core` **com teste de host primeiro** (e, se for regra de segurança, com um teste que falhe sem ela).
2. Driver ou tarefa só depois de a lógica estar testada; manter o `chord_engine` como único escritor do estado musical e o `sc_buzzer` como único dono do LEDC.
3. Valores de prioridade, pilha, fila e calibração são iniciais; mude-os só com medição e registre em `docs/engineering/`.
4. Validar sempre: `dev.ps1 verify`, `dev.ps1 build` (0 avisos), `dev.ps1 sim-build` + `sim`, e revisão do diff. O núcleo mantém cobertura ≥ 98 % das linhas e ≥ 95 % dos ramos; um teste novo de regra de segurança precisa falhar sem a regra.
5. Commits pequenos e atômicos (Conventional Commits em português); nunca commitar `build*/`, `managed_components/` ou `sdkconfig`.
