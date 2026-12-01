# Arquitetura

## Alto-falante autônomo no D33 (2026-12-01)

No perfil `profiles/sdkconfig.speaker`, BUTTON sustenta a fundamental, a terça e a quinta em posição fundamental, sem duplicação na oitava superior. A variação menor baixa a terça um semitom. O acidente desloca as três vozes. NOTE mantém só a fundamental. STRUM conserva seis zonas físicas; as três últimas repetem os graus das três primeiras. Repetir um grau renova sua duração.

O motor publica alturas e volume em uma fila de uma posição. O misturador usa três acumuladores de fase a **48 kHz**. O perfil do falante usa uma onda arredondada pré-calculada por voz, com mais harmônicos ímpares. Após a soma, uma curva suave eleva sinais intermediários preservando a amplitude dos picos e o silêncio. Nesse perfil, os níveis de cada voz percorrem uma rampa de **256 amostras (5,33 ms)** em ataques, solturas e ajustes de ganho. Trocar a altura preserva a fase. O ganho inicial é repartido entre as vozes. No perfil do falante, o misturador examina blocos de 32 amostras e interpola o ganho da componente alternada dentro da margem dos picos adjacentes. O reforço chega a 1,8× quando há margem, com ganho unitário para uma voz. O processamento antecipa até 64 amostras (1,33 ms). O falante toca a música e o acorde de partida uma oitava acima da referência do motor. O visor indica as alturas emitidas.

O perfil do buzzer aplica um timbre de piano a cada voz no D33. O ataque sobe em 5,33 ms. A fundamental leva uma pequena parcela de terceiro harmônico. No ataque, somam-se componentes nas frequências 2×, 3× e 4× da nota. Seus ganhos decaem com uma constante de aproximadamente 85 ms, enquanto o corpo da nota decai com aproximadamente 1,37 s. Ao soltar todas as notas, uma rampa de 42,67 ms amortece a saída. A palhetada repetida renova o ataque. Esses parâmetros foram escolhidos para este instrumento. A inspiração acústica é a tendência dos parciais agudos a perder energia mais rapidamente nas gravações de piano. [Cheng, Dixon e Mauch, *Modelling the Decay of Piano Sounds*](https://webspace.eecs.qmul.ac.uk/s.e.dixon/pub/2015/ChengDixonMauch-ICASSP2015-Decay.pdf).

O I2S envia dois slots de 32 bits que, juntos, formam uma célula PWM de 64 bits por amostra no D33. São 65 larguras possíveis, com transporte do resto fracionário para a amostra seguinte. A taxa física é **3,072 Mbit/s**. Esses bits codificam a largura de pulso de uma saída digital. Os relógios ficam internos. A impedância, o resistor, a montagem e a resposta acústica da peça limitam o volume e o timbre físicos. Os bipes de controle respeitam o volume e a música retoma seu estado ao final.

O visor lê uma cópia do estado por USB. As teclas, o joystick, o sintetizador e o controle de volume executam na ESP32 com a página fechada. As referências a seis cordas, polifonia externa e arpejo no buzzer nas seções abaixo descrevem os perfis anteriores de BLE, cabo e buzzer.


Estado em 2026-11-26. Descreve o que **está implementado**, em que pontos
diverge da proposta do README §3.3.2 e quais parâmetros são configuráveis. O
que depende da placa está marcado e detalhado em `bench-validation.md`.

## Camadas
- **`components/sevenchord_core`** (C11, sem ESP-IDF, FreeRTOS, GPIO, ADC nem BLE): toda a lógica que pode ser testada no PC.
- **`main/`**: tarefas FreeRTOS, drivers (GPIO, ADC1, LEDC, I2C) e o transporte BLE. Só traduz hardware em eventos e eventos em hardware.

### Núcleo puro
| Módulo | Responsabilidade |
|---|---|
| `sevenchord_core` | 7 acordes maiores (fundamentais `60 + {0,2,4,5,7,9,11}`, tríade `{0,4,7}`), 6 cordas por acorde (`base + intervalo[i%3] + 12*(i/3)`), nota MIDI para frequência |
| `sc_strum` | filtro IIR inteiro, zona morta, 6 zonas com histerese, direção, rearme na zona morta e velocidade do cruzamento para velocity 1..127 |
| `sc_engine` | modos STRUM/BUTTON, volume 0..127 por passo, Program Change, rastreio de notas ativas, timeout por nota, link up/down |
| `sc_midi` | mensagens MIDI, codificação e a fila de transmissão `sc_txq` |
| `sc_arp` | arpejador monofônico do buzzer |
| `sc_debounce` | debounce por N amostras estáveis |
| `sc_hit` | detecção de impacto: limiar, janela de pico, período refratário, velocity |

## Tarefas implementadas (main/)
Prioridades, núcleos, pilhas e profundidades de fila estão em `main/sc_config.h`;
são **valores iniciais, a validar na bancada** (ver `bench-validation.md` §7).

| Tarefa | Núcleo | Prio. | Gatilho | Entradas | Saídas |
|---|---|---|---|---|---|
| `scan_buttons` | 1 | 5 | ISR de borda acorda; `esp_timer` de 1 ms só enquanto há atividade (para após 20 varreduras quietas) | 10 GPIOs (7 teclas, "−", "+", botão do joystick) | `button_event_t` em `q_button` (16) |
| `strum` | 1 | 6 | `vTaskDelayUntil` a 1 kHz | ADC1 (eixo Y) com `adc_oneshot_read` | `gesture_event_t` em `q_gesture` (32) |
| `hit` (opcional) | 1 | 5 | ISR do sensor de impacto e/ou amostragem do MPU-6050 a 250 Hz | GPIO 39, I2C 21/22 | `gesture_event_t` (tipo HIT) em `q_gesture` |
| `chord_engine` | livre | 4 | bloqueia em um `QueueSet` (`q_button`, `q_gesture`, `q_link`) com limite de 10 ms para os timeouts | eventos acima | mensagens MIDI para `midi_tx`; bits de modo no grupo de eventos |
| `midi_tx` | livre | 4 | notificação a cada envio e tick de 5 ms | fila `sc_txq` | `esp_ble_midi_send_multi` (um lote por notificação); arpejador e buzzer |
| `feedback` | livre | 2 | bits `LINK_CHANGED`/`MODE_CHANGED` do grupo de eventos | grupo de eventos | padrões de bipe |
| host NimBLE | núcleo do Kconfig | — | criada pela pilha | eventos GATT | `CONNECTED`, `DISCONNECTED`, CCCD → grupo de eventos e `q_link` |
| `sim_input` (só no QEMU) | livre | 5 | script | — | eventos nas filas reais |
| `bench` (só no perfil de bancada) | livre | 5 | script em loop, só roda com o link MIDI ativo | — | eventos nas filas reais (substitui `scan_buttons`, `strum` e `hit`, que não são iniciadas) |

A `chord_engine` é a única escritora do estado musical. O buzzer tem um único
dono (`sc_buzzer`): os bipes de estado seguram um mutex e têm prioridade; a
música (arpejador) nunca espera e retoma sozinha na atualização seguinte.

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
| Recursos | `SEVENCHORD_BLE` (y), `BLE_SELFTEST` (n), `HIT_IMPACT` (n), `HIT_IMPACT_ACTIVE_LOW` (n), `HIT_MPU6050` (n), `DEBUG_LATENCY_PIN` (n), `DIAG_INPUT_LOG` (n), `SIM_SCRIPTED_INPUT` (n; só no perfil QEMU), `BENCH_SCRIPT` (n; só com BLE e fora do QEMU, perfil `profiles/sdkconfig.bench`), `BLE_TX_POWER` (padrão do controlador; 0, −6 ou −12 dBm) |
| Pinos | teclas 13, 14, 4, 16, 17, 18, 19; volume − 23, + 27; botão do joystick 25; joystick Y 35, X 34; buzzer 26; impacto 39; I2C SDA 21, SCL 22; pino de latência 32 |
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
- Os autotestes e a simulação **não** dependem de hardware, mas o QEMU da Espressif não emula Bluetooth, ADC nem LEDC: o perfil de simulação (`profiles/sdkconfig.qemu`) troca esses drivers por um script e por logs.

## Modo de bancada e telemetria
- `SEVENCHORD_BENCH_SCRIPT` (perfil `profiles/sdkconfig.bench`) existe para exercitar motor, fila e BLE MIDI reais com a placa nua. O roteiro injeta eventos nas mesmas filas que os drivers usam; ele não valida teclas, ADC nem buzzer.
- `SEVENCHORD_DIAG_INPUT_LOG` registra a cada 10 s os contadores da `sc_txq`, a pilha livre mínima de cada tarefa (registro em `sc_app_register_task`) e a latência **interna** (da criação do evento até o retorno de `esp_ble_midi_send_multi`). Ela não inclui ISR, debounce nem o intervalo de conexão BLE e não substitui a latência externa.
- O motivo do último reset é registrado no boot (`reset reason`).
- O buzzer fixa o relógio APB do LEDC. Com a seleção automática, o timer de 10 bits usava 1 MHz e não gerava notas acima de ~976 Hz (achado na bancada).
- `SEVENCHORD_BLE_TX_POWER` só reduz a potência do rádio; seu efeito sobre os brown-outs observados na bancada não foi comprovado.

## Divergências adicionadas depois da validação com o hardware
- **Espelho serial do MIDI** (`SEVENCHORD_SERIAL_MIDI`, padrão ligado): a `midi_tx` imprime uma linha `~M <status> <d1> [<d2>]` (hex) por mensagem, depois do envio BLE e mesmo sem host BLE. `tools/serial_midi_synth.py` (`dev.ps1 pc-synth`) toca essas mensagens no sintetizador do Windows. Existe porque o Bluetooth do PC de desenvolvimento não conectou; a polifonia continua vindo de um sintetizador externo, não da placa. Custo: ~1 ms de UART por mensagem na `midi_tx`; a linha é formatada à mão (sem `printf`) para não gastar pilha.
- **Oitava do buzzer** (`SEVENCHORD_BUZZER_OCTAVE_SHIFT`, padrão +1): só a frequência do buzzer sobe (`sc_arp_set_octave_shift`); as notas MIDI enviadas não mudam.
- **Toque de boot** (`SEVENCHORD_BUZZER_BOOT_JINGLE`, padrão ligado): dó-mi-sol-dó pela `feedback`, via `sc_buzzer_status`, para conferir o buzzer de ouvido.
- **Buzzer mudo com host BLE conectado** (`SEVENCHORD_BUZZER_MUTE_WHEN_LINKED`, padrão ligado): a `midi_tx` zera a frequência do buzzer enquanto o link MIDI está ativo; o arpejo continua contando e os bipes de status não mudam. Sem host BLE (inclusive tocando pelo espelho serial) o buzzer continua tocando. Pedido do usuário depois de ouvir o buzzer junto com o som do PC.

## Modos de jogo, joystick e volume (2026-11-27)
Pedido do usuário depois da bancada: tocar sem palhetar, escolhendo a variação do acorde pela direção do joystick.

| Modo (bipes) | Como se toca |
|---|---|
| **BUTTON** (1 bipe, modo inicial) | Segurar uma tecla soa o acorde inteiro. Com a tecla segurada, a **direção do joystick** escolhe a variação: cima = normal, baixo = menor, esquerda = sustenido, direita = bemol. Mudar de direção re-soa o acorde. O centro mantém a variação; soltar a tecla volta ao natural. |
| **NOTE** (2 bipes) | Igual, mas só a nota-raiz soa (nota seca); esquerda/direita sobem/descem meio tom (menor não muda uma nota só). |
| **STRUM** (3 bipes) | Palhetada: o eixo Y toca as seis cordas (descendo = grave para aguda); o eixo X dá sustenido (esquerda) e bemol (direita). |

- **Clique curto** do botão do joystick: BUTTON ↔ NOTE (de STRUM: BUTTON). **Clique longo** (≥ `SEVENCHORD_JOY_LONG_PRESS_MS`, 700 ms): STRUM ↔ BUTTON. O clique longo para a palhetada foi escolha do desenvolvimento, para não colidir com o clique curto; não foi pedido literalmente.
- Núcleo: `sc_xsel` (um eixo vira −1/0/+1 com limiar, histerese e confirmação), `sc_dir` (combina X e Y em cima/baixo/esquerda/direita/centro; na diagonal vale o que já estava escolhido) e `sc_engine_direction`/`sc_engine_joy_click`. O Note Off usa sempre a nota que foi iniciada, então mudar a direção não deixa nota presa (a tempestade aleatória do teste de host cobre as novas operações).
- `strum_task` lê X e Y a cada 5 ms e envia `SC_GESTURE_DIR` só quando a direção muda (com nova tentativa se a fila estiver cheia). Medido na bancada: baixo do ADC em X = esquerda, alto = direita; baixo em Y = cima, alto = baixo (padrão do firmware; inversão por `SEVENCHORD_XSEL_INVERT` / `SEVENCHORD_YSEL_INVERT`).
- **Volume:** limites `SEVENCHORD_VOLUME_MIN` (0) e `SEVENCHORD_VOLUME_MAX` (112, teto para o alto-falante futuro). Sem mensagem ao apertar = no limite. O buzzer dá um bipe agudo no "+", um grave no "−" e dois graves no limite.
- **Perfil só-cabo** (`profiles/sdkconfig.cable`, `dev.ps1 cable-build/cable-flash`): BLE desligado e arpejo do buzzer desligado; o PC toca pelo espelho serial. O firmware padrão continua com BLE.
