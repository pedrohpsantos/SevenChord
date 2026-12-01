# Trabalho Final 2026/2 · SevenChord

**Enquadramento:** **Categoria B** (interação em tempo real com processamento embarcado), aceita pelo professor em 01/12/2026 conforme confirmação do grupo. O SevenChord reproduz parcialmente o instrumento comercial InstaChord+ IC-31 em uma ESP32 DevKit V1 com ESP-IDF v5.5.6, FreeRTOS SMP e NimBLE.

**Base musical e de áudio:** configuração de notas e acordes de 6 cordas em duas oitavas de `45cebc45db6082cfb9c796d4cae73fd35f9f9261`, com buzzer passivo no GPIO 33 via **LEDC PWM em frequência musical** aprimorado (entonação harmônica justa em acordes `5:4`/`6:5`/`3:2`, curva de duty compensada por frequência até 33 %, resposta ao volume `CC 7` e arpejador de 55 ms com articulação de 6 ms), **Visor Web ao vivo** ([`web/`](../../web/) / [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/) com **Violão de 6 cordas** no modo Palhetada) e controle do jingle ***Noite Feliz*** (tocar, parar e repetir em loop).

## Matriz de escopo e evidência

| Critério do enunciado | Implementação e contribuição do grupo | Estado da evidência |
| --- | --- | --- |
| Reprodução parcial do produto (1,0) | Sete teclas escolhem a fundamental (C, D, E, F, G, A, B). O joystick escolhe a variação (maior, menor, sustenido, bemol), alterna modos (`BUTTON`, `NOTE`, `STRUM`) e executa a palhetada de 6 cordas com *velocity* dinâmico. Dois botões ajustam o volume (CC 7) com teto configurável (112). O visor USB substitui o display integrado. | Modos, direções, palhetada, volume, buzzer e `pc-synth` validados na bancada (avaliação de ouvido do usuário em 2026-11-27, ver [bancada](bench-validation.md)). |
| Entradas e saídas (1,5) | Entradas físicas: 7 teclas + 2 botões de volume + botão do joystick (GPIO com pull-up e ISR/debounce) e joystick analógico de 2 eixos (ADC1). Saídas físicas e digitais: buzzer passivo no GPIO 33 (LEDC em frequência musical), BLE MIDI, espelho serial `~M` para sintetizador no PC e visor web `~V1`. IMU (MPU-6050) e sensor de impacto são opcionais e desligados por padrão. | Montagem real fotografada abaixo; pinagem confirmada em [hardware-assumptions.md](hardware-assumptions.md). Categoria B aceita pelo professor em 01/12/2026. |
| Profundidade (3,0) | Núcleo musical próprio em C11 (`components/sevenchord_core/`, sem dependências de hardware): filtro IIR inteiro, zona morta, 6 zonas de palhetada com histerese, rearme e mapeamento de velocidade para *velocity* (`sc_strum`); seletor de eixo e direção com histerese (`sc_xsel`, `sc_dir`); máquina de modos e formação de acordes de 6 cordas em 2 oitavas (`sevenchord_core`, `sc_engine`); arpejador (`sc_arp`); fila MIDI com cancelamento, fusão e reserva (`sc_txq`); relógio musical absoluto com pausa de articulação para os 2 jingles (`sc_jingle`). | Cobertura do núcleo ≥ 98 % das linhas e ≥ 95 % dos ramos, ASan + UBSan, `clang-tidy` e suítes unitárias em [`tests/host/`](../../tests/host/). |
| Robustez (1,5) | Zero notas presas: `sc_txq` nunca descarta `Note Off` (reserva de 16 posições e descarte seletivo de `Note On`); timeout de segurança por nota (10 s em `BUTTON`/`NOTE`, 800 ms de sustain em `STRUM`); `All Notes Off` (CC 123), `Program Change` e `CC 7` na reconexão; interrupção imediata de jingles ao pressionar tecla, clicar ou alterar enlace; brown-out e watchdogs mantidos ligados. | Testes de congestionamento, 300.000 eventos aleatórios (`test_engine.c`), saturação de ADC (`test_strum.c`), oráculo QEMU (`tools/sim_check.py`) com 0 notas presas e `overflow=0` em bancada. |
| ESP-IDF e FreeRTOS (1,5) | ESP32 DevKit V1 (ESP32-D0WD-V3 rev v3.1, 4 MB Flash, CP2102), ESP-IDF v5.5.6, C11, FreeRTOS SMP (tarefas de sensores fixadas no núcleo 1, `chord_engine` como único escritor do estado musical via `QueueSet`, `sc_buzzer` como único dono do LEDC com mutex), NimBLE e `espressif/ble_midi` 0.1.0~2 com serviço GATT registrado no firmware. ISR (`IRAM_ATTR`) apenas notifica. | Código, `dependencies.lock`, tabela completa de tarefas/prioridades/filas em [architecture.md](architecture.md) e comandos reproduzíveis em [DEVELOPMENT.md](../../DEVELOPMENT.md). |
| Comunicação sem fio (1,0) | BLE MIDI (periférico NimBLE, nome `SevenChord`, serviço `03b80e5a-ede8-4b33-a751-6ce34ec4c700`). A tarefa `midi_tx` isola o rádio do motor; na perda de enlace o motor encerra notas ativas e continua operando localmente no buzzer e na USB (`~M` e `~V1`); ao reconectar reenvia CC 123, Program Change e CC 7. | Tráfego real verificado com Android + nRF Connect em [bench-validation.md](bench-validation.md) e queda/reconexão exercitada no simulador QEMU (`sc_sim.c`, passo 7). Windows não completou conexão BLE no notebook de bancada; Android conecta normalmente. |
| Documentação e vídeo (0,5) | Estudo acadêmico do Trabalho 2 no [`README.md`](../../README.md), arquitetura, pinagem, foto real da montagem, guia de compilação, validação de bancada, lista de pendências e roteiro de gravação abaixo. | Documentação completa e alinhada ao firmware entregue. Falta anexar o link/arquivo da gravação final do grupo (até 15 min) com esta revisão. |

## Montagem e arquitetura implementada

![ESP32 DevKit na protoboard com teclas e buzzer passivo no D33](evidencias/montagem-devkit.jpg)

A montagem utiliza a ESP32 DevKit V1 alimentada pela porta USB-C, o joystick alimentado em **3,3 V** (nunca 5 V, respeitando a faixa do ADC1) e o buzzer passivo conectado diretamente entre **GPIO 33 (D33)** e **GND**. Detalhes de pinagem e alimentação em [hardware-assumptions.md](hardware-assumptions.md).

```text
Teclas C D E F G A B  → GPIO 13 14 4 16 17 18 19 → scan_buttons (ISR + debounce) → q_button (16)
Volume −/+ e clique   → GPIO 23/27 e 25          → scan_buttons                  → q_button (16)
Joystick X/Y          → ADC1 GPIO 34/35          → strum (1 kHz, IIR + histerese)→ q_gesture (32)
BLE link (NimBLE)     → GATT CCCD                → sevenchord_ble                → q_link (4)

q_button + q_gesture + q_link → chord_engine (6 cordas, modos, timeout, sc_jingle)
                                  ├→ sc_txq (64, reserva 16) → midi_tx
                                  │    ├→ BLE MIDI (NimBLE, quando conectado)
                                  │    ├→ sc_arp (40 ms, +1 oitava) → sc_buzzer (LEDC 8 % no D33)
                                  │    └→ espelho serial ~M → PC Synth (dev.ps1 pc-synth)
                                  ├→ EventGroup → feedback (bipes de boot/modo/volume/link) → sc_buzzer
                                  └→ sc_live_view (~V1 a cada mudança ou 500 ms) → Visor Web (web/ e Vercel)
```

## Como reproduzir e gravar

No PowerShell 7 (Windows, com ESP-IDF v5.5.6 instalado conforme [DEVELOPMENT.md](../../DEVELOPMENT.md)):

```powershell
.\scripts\dev.ps1 verify                    # testes de host, ASan+UBSan, pytest, lint e cobertura do núcleo
.\scripts\dev.ps1 build                     # compila o firmware padrão (BLE + buzzer LEDC + visor USB + jingles)
.\scripts\dev.ps1 sim-build                 # compila o perfil QEMU
.\scripts\dev.ps1 sim                       # roda o simulador QEMU e valida 0 notas presas / 0 erros
.\scripts\dev.ps1 chip-info -Port COM3      # confere chip e Flash (somente leitura)
.\scripts\dev.ps1 flash -Port COM3          # grava o firmware padrão sem apagar a Flash inteira
```

Para abrir o **Visor ao vivo** com a placa ligada na USB:
- Pelo navegador (Chrome/Edge): abra [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/) e clique em **Conectar USB** (porta CP2102, 115200 baud, sem resetar a placa).
- Localmente: rode `.\scripts\dev.ps1 live-view -Port COM3` e acesse `http://127.0.0.1:8765`.
- Para ouvir no sintetizador do Windows pelo cabo USB (sem abrir o visor ao mesmo tempo na mesma porta COM): `.\scripts\dev.ps1 pc-synth -Port COM3 -Seconds 600`.

## Sete cenários reproduzíveis

| Caso e entrada | Procedimento e resultado esperado | Evidência |
| --- | --- | --- |
| 1 · Acordes de 6 cordas e variações | No modo `BUTTON`, segurar cada tecla (C..B) e mover o joystick (cima = maior, baixo = menor, esquerda = sustenido, direita = bemol). O motor emite as 6 cordas em 2 oitavas (`60 64 67 72 76 79` em Dó maior) e o buzzer arpeja com variação nítida de altura. | `test_core.c`, `test_dir.c`, `test_engine.c`; aprovado de ouvido em bancada (2026-11-27). |
| 2 · Palhetada dinâmica (`STRUM`) | Clique longo no botão do joystick (≥ 700 ms, 3 bipes) e varredura do eixo Y do centro aos extremos. Emite as 6 cordas na ordem correta com *velocity* proporcional à velocidade e sem disparos falsos no retorno. | `test_strum.c` (varreduras e histerese sob oscilação), passo 2 do `sc_sim.c`. |
| 3 · Nota individual e volume | Clique curto no botão do joystick (`NOTE`, 2 bipes) toca apenas a nota-raiz com variação de altura entre as 7 teclas. Botões `−` e `+` variam CC 7 entre 0 e 112 (passo 8), com bipe agudo/grave/duplo no limite. | `test_engine.c` (`test_volume_min_max_limits`), validado em bancada (2026-11-27). |
| 4 · Falha de entrada e timeout | Segurar Sol além de `SEVENCHORD_NOTE_TIMEOUT_MS` (sem soltura) ou injetar leitura ADC `65535`. O motor libera automaticamente todas as notas no timeout e satura o ADC em 12 bits sem *wrap*. | `test_engine.c`, `test_strum.c` (`test_input_edge_cases`), passo 6 do `sc_sim.c`. |
| 5 · Perda e retomada de enlace BLE | Derrubar o enlace com acorde soando, tocar localmente durante a queda e reconectar. Na queda o motor encerra as notas antigas e mantém operação local; na reconexão envia CC 123, Program Change e CC 7 antes de novas notas. | Passo 7 do `sc_sim.c` + `tools/sim_check.py`; sessão BLE Android com nRF Connect em [bench-validation.md](bench-validation.md). |
| 6 · Sobrecarga e reinício | Injetar rajadas de palhetadas e teclas com queda de enlace no meio da tempestade; saturar `sc_txq`. `Note Off` nunca é descartado, contador `overflow` permanece em 0 e o sistema encerra com 0 notas ativas. | `test_midi.c`, tempestade de 300.000 eventos em `test_engine.c`, passos 9–10 do `sc_sim.c`. |
| 7 · Jingle *Noite Feliz* e Visor Web | Acionar *Noite Feliz* pelo site (com ou sem **Repetir em loop**) ou segurar o botão do joystick por 3 s; interromper imediatamente com qualquer tecla ou pelo botão **Parar**; alternar para modo Palhetada e conferir a troca do teclado para o **Violão de 6 cordas**. | `test_jingle.c` (partitura + parser `~J`/`~R`), `tests/tools/test_live_view.py` (quadros `~V1` de 12/14 campos e validação `POST /jingle`). |

## Métricas reais e limites declarados

1. **Função principal (acordes):** `test_triads` e `test_engine` verificam 7 de 7 acordes maiores, menores, sustenidos e bemóis com todas as 6 cordas em duas oitavas (`60..79` em Dó maior) e mapeamento completo de frequências.
2. **Robustez (fila e notas presas):** tempestade determinística de 300.000 eventos com zero notas presas e zero solturas órfãs em host; simulação QEMU (`tools/sim_check.py`) com zero notas ativas ao fim e zero erros; sessões de bancada com `overflow = 0` (169 ciclos na rodada 1) e 560 mensagens MIDI no `pc-synth` em 120 s com zero linhas malformadas e zero notas presas.
3. **Latência e estabilidade:** latência **interna** medida na bancada (criação do evento até retorno de `esp_ble_midi_send_multi`) de **2,954 ms** em média e **41,015 ms** de máximo em 3.317 eventos. Maior trecho contínuo com BLE na USB do notebook: **15,1 minutos** (reinícios por *brown-out*; o detector permanece ligado).
4. **Itens honestamente registrados como Não medido:** latência externa ponta a ponta até o som (exige osciloscópio/analisador lógico; pino opcional `SEVENCHORD_DEBUG_LATENCY_PIN` disponível no GPIO 32), teste contínuo de 30 minutos em fonte externa estável, nível de pressão sonora em dB SPL e sensores opcionais (impacto/MPU-6050).

## Roteiro para a filmagem do grupo (10 a 12 minutos)

1. **0–2 min (Hardware e boot):** mostrar a ESP32 DevKit V1, as 7 teclas, botões de volume `−`/`+`, joystick (3,3 V) e buzzer passivo no D33. Ligar na USB e mostrar o arpejo ascendente de boot (`Dó5-Mi5-Sol5-Dó6`).
2. **2–5 min (Modos, acordes e Visor Web):** abrir [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/) (ou `dev.ps1 live-view`) e demonstrar: (a) modo `BUTTON` com as 7 teclas e variações maior/menor/♯/♭ no joystick, evidenciando a afinação das terças e o equilíbrio grave/agudo no buzzer enquanto o teclado ilumina as 6 notas; (b) clique curto para modo `NOTE` (7 notas individuais); (c) botões de volume `−`/`+` atuando no buzzer e bipes de limite; (d) clique longo (≥ 700 ms) para modo `STRUM` (palhetada), mostrando a troca automática do site para o **Violão de 6 cordas** vibrando em tempo real.
3. **5–7 min (Jingle *Noite Feliz* e PC Synth):** escolher e iniciar *Noite Feliz* pelo próprio site, ativar **Repetir em loop** e demonstrar a interrupção imediata com uma tecla (ou pelo botão **Parar**). Opcionalmente fechar o visor e rodar `dev.ps1 pc-synth` por 20 s para demonstrar o som polifônico no Windows pelo cabo USB.
4. **7–10 min (Comunicação BLE e tolerância a falha no Android):** conectar ao `SevenChord` pelo **nRF Connect for Mobile**, habilitar notificações na característica MIDI (`7772e5db-3868-4112-a1a9-f2669d106bf3`), tocar Dó (notificações chegando), desconectar e tocar Ré localmente no buzzer, reconectar e tocar Mi (mostrando ressincronização com CC 123 e novas notificações).
5. **10–12 min (Verificação automatizada e limites):** exibir a saída de `.\scripts\dev.ps1 verify` (testes de host, cobertura, sanitizers, lint, pytest) e `.\scripts\dev.ps1 sim` (QEMU com 0 notas presas), encerrando com as limitações medidas e itens fora de escopo.
