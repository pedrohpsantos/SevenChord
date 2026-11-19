# Backlog técnico priorizado

Ordem por dependência. Cada item só começa quando os anteriores de que depende
atendem ao critério de conclusão. Nada abaixo foi implementado.

| # | Item | Depende de | Critério de conclusão |
|---|---|---|---|
| 1 | Ler revisão do chip, Flash real e VID/PID da ponte com a placa conectada (placa e pinagem já confirmadas por inspeção visual) | placa na USB | Saída de `esptool.py chip_id` e `flash_id` registrada em `hardware-assumptions.md`; `CONFIG_ESPTOOLPY_FLASHSIZE_*` ajustado se diferente de 4 MB |
| 2 | Primeira gravação segura e leitura do log | 1 | `idf.py -p COMx flash monitor` mostra os logs de `app_main`, incluindo "advertising as SevenChord" (sem `erase-flash`, sem eFuses) |
| 3 | `chord_engine` puro no core: modos, estado de acorde, volume (CC 7) e eventos musicais | — | Testes de host cobrindo transições de modo, limites de volume e saída de `note_event_t` |
| 4 | `scan_buttons`: GPIO, ISR curta, debounce | 1, 2 | Teclas geram `button_event_t` sem repique na bancada; ISR sem chamadas bloqueantes |
| 5 | Integração `chord_engine` + `q_button` (modo *Button*) com as filas do README §3.3.2 | 3, 4 | Cada tecla gera os eventos do acorde esperado, verificado por log |
| 6 | `midi_tx` com BLE MIDI: enviar Note On/Off e CC 7 pelas filas (início da pilha, serviço GATT e anúncio já implementados em `main/sevenchord_ble.c`, não testados em placa) | 2, 5 | Celular ou PC reconhece o "SevenChord", habilita notificações e toca o acorde; leitura vazia da característica aceita pelo host |
| 7 | Proteção contra notas presas e All Notes Off na reconexão | 6 | 30 min contínuos e ciclos de reconexão sem nota presa |
| 8 | `feedback`: saída do buzzer (LEDC) e bipes de estado | 1, 5 | Bipes distintos para modo e estado de conexão |
| 9 | `strum`: ADC1, zonas, histerese, zona morta e *velocity* (lógica no core) | 1, 3 | Lógica das zonas testada no PC; palhetada gera os eventos esperados na bancada |
| 10 | `hit` opcional (sensor de impacto ou IMU) | 1, 9 | Somente se o hardware existir e for validado |
| 11 | Definir prioridades, afinidade de núcleo e tamanhos finais das filas | 5 a 9 | Valores justificados por medição e registrados em `architecture.md` |
| 12 | Medir latência gesto → pacote BLE | 6, 9 | Medição com GPIO de depuração e analisador ou osciloscópio, comparada à meta de 30 ms do README §3.3.8 |

## Decisões que dependem do grupo
- Abrir merge request no GitLab da turma e decidir como publicar o `main` (hoje só o branch `chore/setup-firmware` está no remoto).
