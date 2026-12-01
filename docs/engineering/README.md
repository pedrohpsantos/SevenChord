# Engenharia do SevenChord

Índice central da documentação técnica, evidências de bancada e entregas da disciplina **Fundamentos de Sistemas Embarcados (UnB/FCTE · 2026/2)**.

## Mapa dos documentos

| Documento | Conteúdo |
| --- | --- |
| [trabalho-final.md](trabalho-final.md) | Matriz dos 7 critérios do Trabalho Final (Categoria B), foto real da montagem, 7 cenários reproduzíveis, métricas e roteiro de vídeo |
| [architecture.md](architecture.md) | Camadas (`sevenchord_core` vs `main/`), tarefas FreeRTOS, prioridades, filas, entonação justa/curva do buzzer, jingle e visor web |
| [hardware-assumptions.md](hardware-assumptions.md) | Pinagem real da ESP32 DevKit V1 (30 pinos), alimentação 3,3 V, ponte CP2102 e suposições dos opcionais |
| [bench-validation.md](bench-validation.md) | Roteiro de medições físicas e resultados efetivamente medidos na placa (sem valores fabricados) |
| [setup.md](setup.md) | Histórico de versões, ambiente ESP-IDF v5.5.6 e registros das sessões iniciais |
| [checklist-usuario.md](checklist-usuario.md) | Passo a passo das verificações que exigem montagem física, ouvidos ou celular |
| [next-steps.md](next-steps.md) | Estado consolidado, decisões fora de escopo e pendências de pessoas |

## Interfaces de uso

- **Visor Web ao vivo:** [`web/`](../../web/) (publicado em [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/) via Web Serial ou localmente com `.\scripts\dev.ps1 live-view -Port COM3`). Alterna automaticamente entre **Teclado** (modos Acorde/Nota) e **Violão de 6 cordas** (modo Palhetada) e permite tocar, parar e repetir o jingle **Noite Feliz** na placa.
- **Som no PC pelo cabo:** `.\scripts\dev.ps1 pc-synth -Port COM3 -Seconds 600` (espelho serial `~M`).
- **BLE MIDI:** anúncio `SevenChord` via NimBLE (`espressif/ble_midi 0.1.0~2`).

## Próxima evolução de hardware: alto-falante de 8 Ω com amplificador

O firmware atual conclui o escopo de software e áudio local calibrado para o **buzzer passivo no GPIO 33** (LEDC em frequência musical com entonação justa em acordes, curva de duty compensada por frequência, controle real de volume `CC 7` e articulação suave).

Um alto-falante dinâmico de **8 Ω / 0,5 W** ligado diretamente ao pino GPIO 33 (mesmo com resistor limitador de corrente) opera muito abaixo da potência necessária porque um pino GPIO da ESP32 fornece corrente segura limitada (~12–20 mA a 3,3 V). Quando o grupo incorporar o alto-falante definitivo, basta adicionar um estágio amplificador dedicado entre a ESP32 e o falante — por exemplo:
- **Amplificador I2S classe D (ex.: MAX98357A, 3 W):** alimentação 5 V, entrada digital I2S direto da ESP32 e saída dedicada para 8 Ω; ou
- **Amplificador analógico classe D (ex.: PAM8403):** precedido por filtro passa-baixas RC na saída PWM/DAC para remover a portadora ultrassônica antes do falante.
