# SevenChord — instruções permanentes

## Contexto
Reprodução simplificada do instrumento InstaChord+ IC-31 em uma ESP32, para a
disciplina Fundamentos de Sistemas Embarcados. A referência funcional e
acadêmica é `README.md`, `trabalho.md` e `Lista_de_Sensores.md` (não alterar
sem pedido explícito). A pinagem e a arquitetura de tarefas do README são
**propostas**, não decisões implementadas.

## Stack
- ESP-IDF **v5.5.6** (nativo, não Arduino), target `esp32`. Placa: ESP32 DevKit V1 (DOIT, 30 pinos, USB-C, ESP-WROOM-32), confirmada por inspeção visual. Lido com a placa conectada: ESP32-D0WD-V3 rev v3.1, Flash de 4 MB, ponte CP2102 (porta COM3 neste notebook). Mapa de GPIO em `main/sevenchord_pins.h`, não validado eletricamente.
- C11, CMake, FreeRTOS, NimBLE.
- BLE MIDI via `espressif/ble_midi` **0.1.0~2** (pré-1.0; versão exata no `main/idf_component.yml`, resolução em `dependencies.lock`).
- Testes de host: CMake + CTest, sem frameworks externos.

## Estrutura
- `main/` — aplicação (`app_main`). Hoje só loga versão e a tabela de acordes.
- `components/sevenchord_core/` — lógica musical pura, **sem** ESP-IDF, FreeRTOS, GPIO, ADC ou BLE. Hoje: tabela dos 7 acordes maiores.
- `tests/host/` — testes do core executados no PC.
- `docs/engineering/` — setup, arquitetura, suposições de hardware, backlog.

## Restrições (não violar)
- Sem sintetizador polifônico local: a polifonia vem do celular/PC via BLE MIDI.
- Sem display e sem LEDs na arquitetura principal; retorno ao usuário pelo buzzer passivo.
- Sensor de impacto e IMU são opcionais e não validados; não presumir que existam.
- Sem USB-MIDI: a ESP32 clássica não tem USB nativo.
- Não ativar Secure Boot nem Flash Encryption; não gravar eFuses; não usar `idf.py erase-flash` sem pedido explícito.
- Antes de gravar em uma placa nova ou diferente, rodar `.scriptsdev.ps1 chip-info -Port COMx` (somente leitura) para confirmar chip e Flash; só então `flash`.
- O `ble_midi` 0.1.0~2 não tem `esp_ble_midi_svc_init()`: o serviço GATT é registrado em `main/sevenchord_ble.c` via `esp_ble_conn_add_svc()` (ver `docs/engineering/setup.md`). O firmware anuncia como "SevenChord" no boot (validado em placa com o nRF Connect). `CONFIG_SEVENCHORD_BLE_SELFTEST=y` em `sdkconfig.defaults` é um diagnóstico: desligue quando houver entrada real.
- Funcionalidades do IC-31 comercial não são funcionalidades já existentes do SevenChord.

## Convenções de código
- C11, avisos habilitados (`-Wall -Wextra`; host com `-Wpedantic -Werror`).
- Prefixo `sc_` nas funções e tipos do core. Interfaces pequenas, contratos documentados no cabeçalho.
- Verificar todo retorno `esp_err_t`; nunca engolir erro.
- ISRs curtas: só `xQueueSendFromISR`/`xTaskNotifyFromISR`; sem ADC, I2C ou BLE dentro de ISR.
- Sem prints de depuração, código morto ou TODOs em código entregue.

## Comandos (PowerShell 7, Windows)
Ambiente ESP-IDF (uma vez por sessão):
```powershell
. C:\Espressif\frameworks\esp-idf-v5.5.6\export.ps1
```
Build do firmware:
```powershell
idf.py set-target esp32
idf.py build
```
Testes de host:
```powershell
$env:PATH = "$env:PATH;C:\msys64\mingw64\bin"
cmake -S tests/host -B build-host -G Ninja -DCMAKE_C_COMPILER=C:/msys64/mingw64/bin/gcc.exe
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```
Detalhes e problemas comuns: `DEVELOPMENT.md`.

## Regras para novas funcionalidades
1. Lógica sem dependência de hardware entra em `sevenchord_core` **com teste de host primeiro**.
2. Drivers e tarefas FreeRTOS só depois de a lógica correspondente estar testada; uma funcionalidade por vez, seguindo `docs/engineering/next-steps.md`.
3. Prioridades de tarefas FreeRTOS ainda não foram definidas; registrar a decisão em `docs/engineering/architecture.md` ao defini-las.
4. Validar sempre: testes de host, `idf.py build` sem avisos novos e revisão do diff.
5. Commits pequenos e atômicos (Conventional Commits em português); nunca commitar `build/`, `managed_components/` ou `sdkconfig`.
