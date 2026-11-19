# Arquitetura

## Estado atual (implementado)
- `main/main.c`: `app_main` loga a versão do firmware e do ESP-IDF e a tabela dos sete acordes.
- `components/sevenchord_core`: tabela dos 7 acordes maiores (fundamentais `60 + {0,2,4,5,7,9,11}`, tríade `{0,4,7}`), sem dependência de hardware, testada no PC.
- `espressif/ble_midi` está no grafo de compilação e `app_main` chama `esp_ble_midi_profile_init/deinit` como teste de ligação. A pilha BLE não é iniciada, o serviço GATT não é registrado e nada é anunciado (o componente 0.1.0~2 não registra o serviço sozinho; ver `setup.md`).
- Mapa de GPIO do DevKit V1 em `main/sevenchord_pins.h` (apenas constantes; nenhum driver).
- **Nenhuma tarefa FreeRTOS existe ainda.**

## Arquitetura proposta (README §3.3.2 — proposta, não implementada)
Princípio: as interrupções só registram eventos; o trabalho acontece em
tarefas; as tarefas conversam por filas.

| Tarefa | Responsabilidade | Entradas | Saídas |
|---|---|---|---|
| `scan_buttons` | Leitura dos botões e *debounce* (ISR de borda + `esp_timer` de 1 ms, 5 amostras estáveis) | 7 teclas de acorde, "−", "+", botão do joystick | `button_event_t` → `q_button` |
| `strum` | Aquisição do eixo Y do joystick (ADC1) a 1 kHz, zonas com histerese e zona morta, *velocity* pela velocidade de cruzamento | ADC1 | `gesture_event_t` → `q_gesture` |
| `hit` (opcional) | Sensor de impacto e/ou IMU; hardware não validado | GPIO/I2C | `gesture_event_t` → `q_gesture` |
| `chord_engine` | Acorde, modo (*Strum*/*Button*) e volume; única tarefa que altera o estado do acorde | `q_button`, `q_gesture` | `note_event_t` → `q_midi` |
| `midi_tx` | Envio BLE MIDI e controle do buzzer | `q_midi` | pacotes BLE MIDI; frequência do buzzer |
| `feedback` | Sinais sonoros curtos de modo e conexão | estado do motor, conexão BLE | buzzer |

Além dessas, a pilha NimBLE cria a própria tarefa de *host*.

### Filas
Valores **iniciais, a ajustar na bancada** (README §3.3.2): `q_button` 16
itens, `q_gesture` 32 itens, `q_midi` 64 itens.

### Prioridades das tarefas
**Pendentes de definição.** Nenhuma prioridade numérica foi decidida; deve ser
definida e justificada (inclusive afinidade de núcleo) quando as tarefas forem
implementadas, com base em medições.

### Regras de projeto propostas
- ISRs curtas: só `xQueueSendFromISR`/`xTaskNotifyFromISR`; nenhuma chamada de ADC, I2C ou BLE em ISR (`adc_oneshot_read` não deve ser usado em ISR).
- Notas nunca presas: `Note Off` não pode ser descartado (fila separada ou reserva de espaço); *Note On* pode ser descartado sob congestionamento; cada nota tem *timeout* como rede de segurança.
- Desconexão BLE: zerar o estado do motor e enviar "All Notes Off" ao reconectar.
- A lógica de acordes, zonas do *strum* e escala de *velocity* ficam no `sevenchord_core`, testáveis no PC.
- Retorno sem tela: bipes do buzzer (1 bipe = *Strum*, 2 bipes = *Button*, agudo = BLE conectado, grave = desconectado).

### Fluxo de dados (proposto)
```mermaid
flowchart TB
  ISRB["ISR de borda (GPIO)"] --> TB["scan_buttons"]
  TIM["esp_timer 1 ms"] --> TB
  TB -->|button_event_t| QB[("q_button")]
  ADCJ["ADC1: joystick"] --> TS["strum"]
  TS -->|gesture_event_t| QG[("q_gesture")]
  TH["hit (opcional)"] -->|gesture_event_t| QG
  QB --> CE["chord_engine"]
  QG --> CE
  CE -->|note_event_t| QM[("q_midi")]
  QM --> TX["midi_tx"]
  TX --> BLE["BLE MIDI"]
  TX --> BZ["buzzer (LEDC)"]
  CE --> FB["feedback"]
```

## Decisões não óbvias já tomadas
- `sevenchord_core` valida o enum com `(unsigned)chord < (unsigned)SC_CHORD_COUNT`, porque o tipo subjacente de um enum em C11 é definido pela implementação; assim valores negativos e acima do limite são rejeitados sem aviso de comparação.
- Em erro, as funções do core não escrevem nas saídas.
- `CONFIG_FREERTOS_HZ=1000` já está nos defaults, pois a amostragem de 1 ms do joystick depende disso.
- Alternativa registrada no README §3.3.9: se o `ble_midi` se mostrar inadequado, implementar o serviço GATT diretamente sobre NimBLE; não foi feito.
