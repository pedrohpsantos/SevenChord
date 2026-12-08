# Engenharia do SevenChord

Índice da documentação técnica, pinagem e registros de bancada do projeto **SevenChord** (ESP32 · ESP-IDF v5.5.6 · FreeRTOS SMP · NimBLE).

![Protótipo SevenChord montado em protoboard](evidencias/montagem-devkit.jpg)

## Documentos técnicos

| Documento | Conteúdo |
| --- | --- |
| [architecture.md](architecture.md) | Camadas (`sevenchord_core` vs `main/`), tarefas FreeRTOS, prioridades, filas, sintetizador `sc_mix`, feedback de volume, jingle e limitações conhecidas |
| [audio.md](audio.md) | Síntese polifônica simultânea via I2S0 PDM em `D33`, perfil `speaker` e guia de amplificação para o alto-falante `8 Ω / 0,5 W` (PAM8403 / LM386 / MAX98357A) |
| [site.md](site.md) | Visor Web ao vivo em [`web/`](../../web/) com **USB (Web Serial)** e **Bluetooth (Web Bluetooth / GATT)**, modo Violão e controle dos 3 jingles natalinos |
| [hardware-assumptions.md](hardware-assumptions.md) | Pinagem confirmada da ESP32 DevKit V1 (30 pinos), alimentação 3,3 V, ponte CP2102 e módulos opcionais |
| [bench-validation.md](bench-validation.md) | Roteiro de validação e resultados medidos na placa física |
| [setup.md](setup.md) | Versões de ferramentas, ambiente ESP-IDF v5.5.6 e registros iniciais de bancada |
| [../estudo-ic31.md](../estudo-ic31.md) | Estudo técnico do instrumento de referência InstaChord+ IC-31 |

## Interfaces principais

- **Áudio simultâneo na placa (`D33`):** síntese polifônica de 6 vozes (`sc_mix` + `sc_audio_pdm` via I2S0 PDM TX) funcionando no buzzer passivo (`dev.ps1 flash`) e com perfil dedicado para alto-falante de 8 Ω (`dev.ps1 speaker-flash`). Ver [audio.md](audio.md).
- **Visor Web ao vivo:** [`web/`](../../web/) publicado em [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/) com **Conectar USB** (Web Serial) e **Conectar Bluetooth** (Web Bluetooth), além da ponte local `.\scripts\dev.ps1 live-view -Port COM3`. Ver [site.md](site.md).
- **Som no PC pelo cabo:** `.\scripts\dev.ps1 pc-synth -Port COM3 -Seconds 600` (espelho serial `~M`).
- **BLE MIDI:** anúncio `SevenChord` via NimBLE (`espressif/ble_midi 0.1.0~2`).
