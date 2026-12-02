# Engenharia do SevenChord

Índice central da documentação técnica, evidências de bancada e entregas da disciplina **Fundamentos de Sistemas Embarcados (UnB/FCTE · 2026/2)**.

## Mapa dos documentos

| Documento | Conteúdo |
| --- | --- |
| [trabalho-final.md](trabalho-final.md) | Matriz dos 7 critérios do Trabalho Final (Categoria B), foto real da montagem, 7 cenários reproduzíveis, métricas e roteiro de vídeo |
| [audio.md](audio.md) | Síntese polifônica simultânea via I2S0 PDM em `D33`, perfil `speaker` e guia de amplificador externo (**PAM8403** / **MAX98357A** / estágio NPN) |
| [site.md](site.md) | Visor Web ao vivo em [`web/`](../../web/) com **USB (Web Serial)** e **Bluetooth (Web Bluetooth / GATT)**, modo Violão e controle de *Noite Feliz* |
| [architecture.md](architecture.md) | Camadas (`sevenchord_core` vs `main/`), tarefas FreeRTOS, prioridades, filas, sintetizador `sc_mix`, jingle e visor |
| [hardware-assumptions.md](hardware-assumptions.md) | Pinagem real da ESP32 DevKit V1 (30 pinos), alimentação 3,3 V, ponte CP2102 e suposições dos opcionais |
| [bench-validation.md](bench-validation.md) | Roteiro de medições físicas e resultados efetivamente medidos na placa (sem valores fabricados) |
| [setup.md](setup.md) | Histórico de versões, ambiente ESP-IDF v5.5.6 e registros das sessões iniciais |
| [checklist-usuario.md](checklist-usuario.md) | Passo a passo das verificações que exigem montagem física, ouvidos ou celular |
| [next-steps.md](next-steps.md) | Estado consolidado, decisões fora de escopo e pendências de pessoas |

## Interfaces de uso

- **Áudio simultâneo na placa (`D33`):** síntese polifônica de 6 vozes (`sc_mix` + `sc_audio_pdm` via I2S0 PDM TX) funcionando no buzzer passivo (`dev.ps1 flash`) e com perfil dedicado para alto-falante de 8 Ω (`dev.ps1 speaker-flash`). Ver [audio.md](audio.md).
- **Visor Web ao vivo:** [`web/`](../../web/) publicado em [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/) com **Conectar USB** (Web Serial) e **Conectar Bluetooth** (Web Bluetooth), além da ponte local `.\scripts\dev.ps1 live-view -Port COM3`. Ver [site.md](site.md).
- **Som no PC pelo cabo:** `.\scripts\dev.ps1 pc-synth -Port COM3 -Seconds 600` (espelho serial `~M`).
- **BLE MIDI:** anúncio `SevenChord` via NimBLE (`espressif/ble_midi 0.1.0~2`).
