# Arquitetura

Estado em 2026-11-26. Descreve o que **está implementado**, em que pontos
diverge da proposta do README §3.3.2 e quais parâmetros são configuráveis. O
que depende da placa está marcado e detalhado em `bench-validation.md`.

## Camadas
- **`components/sevenchord_core`** (C11, sem ESP-IDF, FreeRTOS, GPIO, ADC nem BLE): toda a lógica que pode ser testada no PC.
- **`main/`**: tarefas FreeRTOS, drivers (GPIO, ADC1, I2S0 PDM, LEDC legado, I2C) e o transporte BLE (MIDI + Live View). Só traduz hardware em eventos e eventos em hardware.

### Núcleo puro
| Módulo | Responsabilidade |
|---|---|
| `sevenchord_core` | 7 acordes maiores/menores com acidentes (`60 + {0,2,4,5,7,9,11}`), 6 cordas por acorde (`base + intervalo[i%3] + 12*(i/3)`), nota MIDI para frequência e curva de duty do modo LEDC legado (`sc_buzzer_duty_for_hz`) |
| `sc_strum` | filtro IIR inteiro, zona morta, 6 zonas com histerese, direção, rearme na zona morta e velocidade do cruzamento para velocity 1..127 |
| `sc_engine` | modos STRUM (6 cordas) / BUTTON (tríade simultânea de 3 notas) / NOTE (1 nota), volume 0..127 por passo, Program Change, rastreio de notas ativas, timeout por nota, link up/down |
| `sc_midi` | mensagens MIDI, codificação e a fila de transmissão `sc_txq` |
| `sc_mix` | sintetizador polifônico PCM 16 bits @ 32 kHz (6 vozes simultâneas de corda de nylon dedilhada com tabela dupla `k_wave_pluck` → `k_wave_body` sem DC, ataque suave de `~11 ms`, decaimento harmônico/dinâmico natural, cauda exponencial de `~215 ms`, entonação justa `5:4`/`6:5`/`3:2` opcional, limitador suave, modo `speaker_boost`, canal de status prioritário e curva de frequência/nível para feedback proporcional de volume) |
| `sc_arp` | arpejador monofônico legado (LEDC) com entonação harmônica justa e micro-articulação (`gate_ms`) |
| `sc_jingle` | 3 jingles natalinos em tempo absoluto por modo conferidos em partitura — *Noite Feliz* (Nota), *All I Want for Christmas Is You* (Acorde, tríades de 3 notas em Sol maior a 150 BPM: Intro `G–Em–C–D`, Verso `G–C–Cm`, Refrão `G–B–Em–Cm–G–E–Am–D–G`) e *Last Christmas* (Violão, rasgueado acústico suave de 6 cordas `↓`/`↑` a 108 BPM com 2 compassos por acorde em `C → Am → Dm → G`, cascata `38 ms` e atenuação nas cordas agudas) — mais parser estrito de comandos USB/BLE (`~J` / `~R`) |
| `sc_debounce` | debounce por N amostras estáveis |
| `sc_hit` | detecção de impacto: limiar, janela de pico, período refratário, velocity |

## Tarefas implementadas (main/)
Prioridades, núcleos, pilhas e profundidades de fila estão em `main/sc_config.h`;
são **valores iniciais, a validar na bancada** (ver `bench-validation.md` §7).

| Tarefa | Núcleo | Prio. | Gatilho | Entradas | Saídas |
|---|---|---|---|---|---|
| `scan_buttons` | 1 | 5 | ISR de borda acorda; `esp_timer` de 1 ms só enquanto há atividade (para após 20 varreduras quietas) | 10 GPIOs (7 teclas, "−", "+", botão do joystick) | `button_event_t` em `q_button` (16) |
| `strum` | 1 | 6 | `vTaskDelayUntil` a 1 kHz | ADC1 (eixo Y e X) com `adc_oneshot_read` | `gesture_event_t` em `q_gesture` (32) |
| `audio_pdm` (no perfil `speaker`) | 1 | 5 | notificação ao receber notas/status; DMA 256 amostras (8 ms) enquanto ativo | `sc_mix_t` sob mutex (`sc_audio_pdm.c`) | I2S0 Sigma-Delta PDM TX (4,096 MHz) no GPIO 33 (`D33`); estaciona pino em `0 V` no silêncio |
| `hit` (opcional) | 1 | 5 | ISR do sensor de impacto e/ou amostragem do MPU-6050 a 250 Hz | GPIO 39, I2C 21/22 | `gesture_event_t` (tipo HIT) em `q_gesture` |
| `chord_engine` | livre | 4 | bloqueia em um `QueueSet` (`q_button`, `q_gesture`, `q_link`, `q_jingle`) com limite de 10 ms para os timeouts | eventos acima | mensagens MIDI para `midi_tx`; bits de modo/volume no grupo de eventos |
| `midi_tx` | livre | 4 | notificação a cada envio e tick de 5 ms | fila `sc_txq` | `esp_ble_midi_send_multi`; eventos polifônicos para `sc_audio_pdm` (ou `sc_arp`/`sc_buzzer`); espelho `~M` |
| `feedback` | livre | 2 | bits `LINK_CHANGED`/`MODE_CHANGED`/`VOL_*` do grupo de eventos | grupo de eventos | padrões de bipe (`sc_buzzer_status`) |
| `live_view` | livre | 1 | `xQueuePeek` (20 ms) / *heartbeat* de 500 ms + leitura não-bloqueante de `STDIN` | estado do motor, nota ativa e comandos USB `~J`/`~R` | linhas `~V1` (14 campos) via USB e BLE GATT (`sevenchord_ble_notify_view`); `sc_jingle_cmd_t` em `q_jingle` (4) |
| host NimBLE | núcleo do Kconfig | — | criada pela pilha | eventos GATT (serviços BLE MIDI + Live View) | `CONNECTED`, `DISCONNECTED`, CCCD MIDI → `q_link`; escrita Live View CMD → `q_jingle` |
| `sim_input` (só no QEMU) | livre | 5 | script | — | eventos nas filas reais |
| `bench` (só no perfil de bancada) | livre | 5 | script em loop, só roda com o link MIDI ativo | — | eventos nas filas reais (substitui `scan_buttons`, `strum` e `hit`, que não são iniciadas) |

A `chord_engine` é a única escritora do estado musical. A saída de áudio em `GPIO 33` tem um único
dono (`sc_buzzer` via LEDC no perfil padrão do buzzer passivo, ou `sc_audio_pdm` via I2S0 PDM no
perfil `speaker`): os bipes de status sempre têm prioridade e a música retoma suavemente ao fim do
padrão. Detalhes do áudio em [audio.md](audio.md) e do visor web em [site.md](site.md).

### Fluxo
```mermaid
flowchart TB
  ISRB["ISR de borda (IRAM_ATTR, só notifica)"] --> TB["scan_buttons: debounce"]
  TIM["esp_timer 1 ms"] --> TB
  TB -->|button_event_t| QB[("q_button 16")]
  ADCJ["ADC1: joystick Y"] --> TS["strum 1 kHz, núcleo 1"]
  TS -->|gesture_event_t| QG[("q_gesture 32")]
  TH["hit (opcional)"] -->|gesture_event_t| QG
  BLEH["host NimBLE: conexão, CCCD"] -->|q_link| QL[("q_link 4")]
  QB --> CE["chord_engine (QueueSet)"]
  QG --> CE
  QL --> CE
  CE -->|mensagens MIDI| TXQ[("sc_txq 64, reserva 16")]
  TXQ --> TX["midi_tx"]
  TX --> BLE["esp_ble_midi_send_multi"]
  TX --> ARP["sc_arp"] --> BZ["sc_buzzer (LEDC)"]
  CE -->|EventGroup| FB["feedback"] --> BZ
```

## Regras de segurança implementadas
- **ISR:** só `button_isr` (botões) e `impact_isr` (opcional), ambas `IRAM_ATTR`, que apenas chamam `xTaskNotifyFromISR`. Nenhuma chama ADC, I2C, BLE, fila nem `ESP_LOG*`.
- **Zero notas presas:**
  - o motor emite exatamente um Note Off por Note On, ao soltar a tecla, trocar de acorde ou de modo, no timeout (`SEVENCHORD_NOTE_TIMEOUT_MS` para teclas seguradas, `SEVENCHORD_STRUM_SUSTAIN_MS` para cordas palhetadas) e na queda do link;
  - ao reconectar (notificações ligadas) envia CC 123 (All Notes Off), Program Change e CC 7;
  - a fila `sc_txq` só descarta Note On (reserva de 16 posições para o resto), cancela o Note On pendente quando chega seu Note Off, junta CC 7 e Program Change repetidos, colapsa All Notes Off redundantes e, cheia, descarta um Note On pendente antes de perder um Note Off; o contador `overflow` deve ficar em 0.
- **Proteções de hardware:** brown-out e watchdogs ligados em `sdkconfig.defaults`; Secure Boot e Flash Encryption **desligados** de propósito (eFuses irreversíveis).
- **Falha de periférico não derruba o resto:** `main.c` registra o erro de cada subsistema opcional e continua; sem o ADC (calibração inválida) o modo BUTTON segue funcionando; sem MPU-6050 só o hit por IMU desliga.

## Implementado versus proposto (README §3.3.2)
| Proposta | Implementado | Motivo |
|---|---|---|
| `q_midi` de 64 itens como fila FreeRTOS | `sc_txq`, um anel FIFO de 64 posições com 16 reservadas, protegido por mutex, mais notificação de tarefa | garante a ordem Note On/Off, permite cancelar e fundir mensagens e fica testável no PC |
| Filas `q_button` 16, `q_gesture` 32 | iguais; acrescentada `q_link` (4) | o engine é a única escritora do estado, então o link também chega por fila |
| Debounce por `esp_timer` periódico de 1 ms | igual, mas o timer só roda enquanto há atividade | economia de CPU; 5 amostras estáveis (`SEVENCHORD_DEBOUNCE_SAMPLES`) |
| `midi_tx` aciona o buzzer | o arpejador (`sc_arp`) toca as notas seguradas em ordem, uma a cada `SEVENCHORD_ARP_STEP_MS` | o buzzer é monofônico |
| `hit` gera um evento de gesto | gera um HIT que o motor converte em palhetada rápida das 6 cordas (modo STRUM, acorde escolhido) | a proposta não define o efeito do Hit |
| "Link" = host conectado | link MIDI = host conectado **e** notificações habilitadas | só então o BLE aceita enviar |
| Soltar a tecla em STRUM | o acorde continua escolhido; as cordas soam até o fim do sustain | as cordas palhetadas não têm evento de soltar |
| Prioridades de tarefa | definidas como valores iniciais (`sc_config.h`) | a proposta não as fixava; a validar |

## Parâmetros do Kconfig (`idf.py menuconfig` > SevenChord)
| Grupo | Opções (padrão) |
|---|---|
| Recursos | `SEVENCHORD_BLE` (y), `SEVENCHORD_AUDIO_LEDC_ARP` (padrão para buzzer passivo; `SEVENCHORD_AUDIO_PDM_POLY` + `SEVENCHORD_SPEAKER_BOOST` + `SEVENCHORD_BUZZER_JUST_INTONATION` no perfil `profiles/sdkconfig.speaker`), `SEVENCHORD_SERIAL_MIDI` (y), `SEVENCHORD_LIVE_VIEW` (y fora do QEMU/bench), `SEVENCHORD_BUZZER_BOOT_JINGLE` (y), `BLE_SELFTEST` (n), `HIT_IMPACT` (n), `HIT_IMPACT_ACTIVE_LOW` (n), `HIT_MPU6050` (n), `DEBUG_LATENCY_PIN` (n), `DIAG_INPUT_LOG` (n), `SIM_SCRIPTED_INPUT` (n; só no perfil QEMU), `BENCH_SCRIPT` (n; só com BLE e fora do QEMU, perfil `profiles/sdkconfig.bench`), `BLE_TX_POWER` (padrão do controlador; 0, −6 ou −12 dBm) |
| Pinos | teclas 13, 14, 4, 16, 17, 18, 19; volume − 23, + 27; botão do joystick 25; joystick Y 35, X 34; buzzer 33; impacto 39; I2C SDA 21, SCL 22; pino de latência 32 |
| Palhetada | centro 2048, zona morta 300, histerese 60, `IIR_SHIFT` 1, velocidade mín./máx. 10/200 (décimos de código/ms), velocity 20..127 |
| Motor | canal MIDI 0, passo de volume 8, volume inicial 100, Program Change 0, velocity do BUTTON 100, timeout de nota 10000 ms, sustain da palhetada 800 ms |
| Outros | debounce 5 amostras, passo do arpejo 40 ms, refratário do hit 30 ms, limiar/pico do MPU-6050 1500/6000 mg, velocity padrão do hit 100 |

Todos os valores de calibração são **iniciais**, não medidos.

## Decisões não óbvias
- `sevenchord_core` valida o enum com `(unsigned)chord < (unsigned)SC_CHORD_COUNT`: o tipo subjacente de um enum em C11 é definido pela implementação.
- Em erro, as funções do core não escrevem nas saídas.
- `CONFIG_FREERTOS_HZ=1000` está nos defaults: a amostragem de 1 ms do joystick depende dele (há `_Static_assert` no código).
- `REQUIRES` do `main` lista sempre os componentes BLE: o CMake avalia `REQUIRES` antes do sdkconfig; só as fontes (`sevenchord_ble.c`) dependem do Kconfig.
- O `ble_midi` 0.1.0~2 não tem `esp_ble_midi_svc_init()`; o serviço GATT BLE-MIDI é registrado em `main/sevenchord_ble.c` com `esp_ble_conn_add_svc()` (ver `setup.md`).
- Os autotestes e a simulação **não** dependem de hardware, mas o QEMU da Espressif não emula Bluetooth, ADC, I2S PDM nem LEDC: o perfil de simulação (`profiles/sdkconfig.qemu`) troca esses drivers por um script e por logs.

## Modo de bancada e telemetria
- `SEVENCHORD_BENCH_SCRIPT` (perfil `profiles/sdkconfig.bench`) existe para exercitar motor, fila e BLE MIDI reais com a placa nua. O roteiro injeta eventos nas mesmas filas que os drivers usam; ele não valida teclas, ADC nem buzzer.
- `SEVENCHORD_DIAG_INPUT_LOG` registra a cada 10 s os contadores da `sc_txq`, a pilha livre mínima de cada tarefa (registro em `sc_app_register_task`) e a latência **interna** (da criação do evento até o retorno de `esp_ble_midi_send_multi`). Ela não inclui ISR, debounce nem o intervalo de conexão BLE e não substitui a latência externa.
- O motivo do último reset é registrado no boot (`reset reason`).
- O buzzer fixa o relógio APB do LEDC. Com a seleção automática, o timer de 10 bits usava 1 MHz e não gerava notas acima de ~976 Hz (achado na bancada).
- `SEVENCHORD_BLE_TX_POWER` só reduz a potência do rádio; seu efeito sobre os brown-outs observados na bancada não foi comprovado.

## Divergências adicionadas depois da validação com o hardware
- **Espelho serial do MIDI** (`SEVENCHORD_SERIAL_MIDI`, padrão ligado): a `midi_tx` imprime uma linha `~M <status> <d1> [<d2>]` (hex) por mensagem, depois do envio BLE e mesmo sem host BLE. `tools/serial_midi_synth.py` (`dev.ps1 pc-synth`) toca essas mensagens no sintetizador do Windows. Custo: ~1 ms de UART por mensagem na `midi_tx`; a linha é formatada à mão (sem `printf`) para economizar pilha.
- **Oitava do áudio local** (`SEVENCHORD_BUZZER_OCTAVE_SHIFT`, padrão +1 no buzzer e 0 no perfil `speaker`): desloca apenas a síntese local; as notas MIDI enviadas permanecem inalteradas.
- **Toque de boot** (`SEVENCHORD_BUZZER_BOOT_JINGLE`, padrão ligado): dó-mi-sol-dó pela `feedback`, via `sc_buzzer_status`, para confirmação imediata da saída de áudio ao energizar.
- **Áudio local mudo com host BLE MIDI conectado** (`SEVENCHORD_BUZZER_MUTE_WHEN_LINKED`, padrão ligado): silencia a música local enquanto um sintetizador BLE MIDI assina a característica MIDI; os bipes de status e a assinatura do Visor Web Bluetooth não são silenciados.

## Modos de jogo, joystick e volume

| Modo (bipes) | Como se toca |
|---|---|
| **BUTTON** (1 bipe, modo inicial) | Segurar uma tecla soa o acorde inteiro simultaneamente. Com a tecla segurada, a **direção do joystick** escolhe a variação: cima = normal, baixo = menor, esquerda = sustenido, direita = bemol. Mudar de direção re-soa o acorde. O centro mantém a variação; soltar a tecla volta ao natural. |
| **NOTE** (2 bipes) | Igual, mas só a nota-raiz soa; esquerda/direita sobem/descem meio tom. |
| **STRUM** (3 bipes) | Palhetada: o eixo Y toca as seis cordas (descendo = grave para aguda); o eixo X dá sustenido (esquerda) e bemol (direita). |

- **Clique curto** do botão do joystick: BUTTON ↔ NOTE (de STRUM: BUTTON). **Clique longo** (≥ `SEVENCHORD_JOY_LONG_PRESS_MS`, 700 ms): STRUM ↔ BUTTON. **Segurar longo** (≥ `SEVENCHORD_JOY_JINGLE_HOLD_MS`, 3000 ms): inicia o jingle do modo atual (`sc_jingle_song_for_mode`: *Noite Feliz* em NOTE, *All I Want for Christmas Is You* em BUTTON, *Last Christmas* em STRUM), que também pode ser controlado (`~J` / `~R`) diretamente pelo visor web; emite `Note On`/`Note Off` reais pelo mesmo caminho de `midi_tx`, e qualquer tecla, clique, palhetada ou troca de enlace interrompe imediatamente com `Note Off`.
- Núcleo: `sc_xsel` (um eixo vira −1/0/+1 com limiar, histerese e confirmação), `sc_dir` (combina X e Y em cima/baixo/esquerda/direita/centro; na diagonal vale o que já estava escolhido) e `sc_engine_direction`/`sc_engine_joy_click`. O Note Off usa sempre a nota que foi iniciada, então mudar a direção não deixa nota presa.
- `strum_task` lê X e Y a cada 5 ms e envia `SC_GESTURE_DIR` só quando a direção muda (com nova tentativa se a fila estiver cheia). Medido na bancada: baixo do ADC em X = esquerda, alto = direita; baixo em Y = cima, alto = baixo (inversão opcional por `SEVENCHORD_XSEL_INVERT` / `SEVENCHORD_YSEL_INVERT`).
- **Volume com retorno proporcional:** limites `SEVENCHORD_VOLUME_MIN` (0) e `SEVENCHORD_VOLUME_MAX` (112 no padrão, 127 no perfil `speaker`). Cada aperto em `+` emite um bipe duplo curto ascendente e cada aperto em `−` um bipe duplo descendente, ambos escalados em **amplitude e altura** (`440 Hz` a `1568 Hz`) conforme o nível atual; atingir o mínimo produz dois bipes graves suaves (`330 Hz`) e atingir o teto produz dois bipes agudos firmes (`1568 Hz`).
- **Perfil só-cabo** (`profiles/sdkconfig.cable`, `dev.ps1 cable-build/cable-flash`): BLE desligado e música local silenciada; o PC toca pelo espelho serial.
- **Perfil alto-falante 8 Ω** (`profiles/sdkconfig.speaker`, `dev.ps1 speaker-build/speaker-flash`): ativa `SEVENCHORD_SPEAKER_BOOST=y`, `OCTAVE_SHIFT=0` e volume até 127 no mesmo pino `D33` (ver [audio.md](audio.md)).

## Limitações conhecidas
- O QEMU da Espressif não emula Bluetooth, ADC, I2S PDM nem LEDC; o simulador valida o núcleo, as tarefas FreeRTOS e o fluxo MIDI, não os periféricos físicos.
- O componente `espressif/ble_midi` `0.1.0~2` é pré-1.0 e não registra o serviço GATT sozinho (registrado diretamente em `main/sevenchord_ble.c`).
- O enlace BLE não exige pareamento (ver `SECURITY.md`).
- Em portas USB com corrente limitada, os picos do rádio BLE podem acionar o detector de *brown-out* (mantido ligado); recomenda-se fonte 5 V estável ou power bank.
- O adaptador Bluetooth MediaTek MT7921 do notebook de desenvolvimento não concluiu conexão BLE com a ESP32; em Android Chrome e outros adaptadores BLE a conexão ocorre normalmente.
- Latência externa (osciloscópio/analisador lógico no GPIO 32), teste contínuo de 30 minutos em fonte dedicada e sensores opcionais (impacto/MPU-6050) permanecem registrados como **Não medido** em [`bench-validation.md`](bench-validation.md).
