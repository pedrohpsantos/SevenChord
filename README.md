# SevenChord

[![CI](https://github.com/pedrohpsantos/sevenchord-380/actions/workflows/ci.yml/badge.svg)](https://github.com/pedrohpsantos/sevenchord-380/actions/workflows/ci.yml)
[![ESP-IDF v5.5.6](https://img.shields.io/badge/ESP--IDF-v5.5.6-E7352C?logo=espressif&logoColor=white)](DEVELOPMENT.md)
[![Licença: MIT](https://img.shields.io/badge/Licen%C3%A7a-MIT-17362c)](LICENSE)
[![Visor Web](https://img.shields.io/badge/Visor%20Web-USB%20%2B%20Bluetooth-235347)](https://sevenchord-visor.vercel.app/)

Instrumento musical eletrônico embarcado em **ESP32 (ESP-IDF v5.5.6 · C11 · FreeRTOS SMP · NimBLE)** inspirado no **InstaChord+ IC-31**, desenvolvido para a disciplina **Fundamentos de Sistemas Embarcados (UnB/FCTE · 2026/2)**.

![Montagem do protótipo SevenChord em protoboard com ESP32 DevKit V1](docs/engineering/evidencias/montagem-devkit.jpg)

**Vídeo da apresentação do Trabalho Final:** [`docs/apresentacao.mp4`](docs/apresentacao.mp4) (armazenado com Git LFS; rode `git lfs pull` depois de clonar).

---

## Principais recursos

- **Áudio local no GPIO 33 (`D33`) para buzzer passivo e alto-falante `8 Ω`:** no perfil padrão (`build` / `flash`), o buzzer passivo direto em `D33 ↔ GND` usa **LEDC PWM** (afinação 12-TET de `45cebc45`, duty base `8 %` escalado pelo volume `CC 7`, oitava `+1`, arpejo contínuo de `40 ms`); no [perfil `speaker`](profiles/sdkconfig.speaker) (`speaker-build` / `speaker-flash`), o sintetizador PCM 16 bits @ 32 kHz (`components/sevenchord_core/sc_mix.c`) toca **acordes simultâneos reais** (3 notas da tríade no modo Acorde; até 6 vozes na Palhetada) via **I2S0 Sigma-Delta PDM TX (4,096 MHz)** para alto-falante `8 Ω / 0,5 W` com filtro RC e amplificador PAM8403.
- **Três modos de execução e variações no joystick:**
  - **Acorde (`BUTTON`, modo inicial):** segure uma das 7 teclas (`C..B`) para soar **exatamente as 3 notas simultâneas da tríade** (sem duplicação de oitava e sem arpejo), direcionando o joystick para variar em tempo real (cima = maior, baixo = menor, esquerda = sustenido, direita = bemol).
  - **Nota (`NOTE`, clique curto):** toca a nota fundamental com alteração `♯`/`♭`.
  - **Palhetada (`STRUM`, clique longo ≥ 700 ms):** varredura dinâmica de 6 cordas em duas oitavas no eixo Y com *velocity* proporcional à velocidade do gesto.
- **Volume com retorno sonoro proporcional (`−` / `+`):** botões em `D23` e `D27` ajustam o volume (`CC 7`) com bipes ascendentes/descendentes que acompanham tanto a **intensidade** quanto a **altura** do nível atual, distinguindo limite mínimo e máximo.
- **BLE MIDI + espelho USB:** envia MIDI sem fio via NimBLE (`SevenChord`, serviço `03b80e5a-ede8-4b33-a751-6ce34ec4c700`) e espelha pela USB (`~M`) para tocar no sintetizador do PC (`dev.ps1 pc-synth`), com fila protegida que nunca descarta `Note Off` e timeouts de segurança (zero notas presas).
- **Visor Web ao vivo (USB + Web Bluetooth) e 3 jingles natalinos por modo:** interface estática em [`web/`](web/) hospedada em **[sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/)** — alterna automaticamente entre teclado (destaque simultâneo das 3 notas no modo Acorde) e **Violão de 6 cordas** no modo Palhetada, e controla 3 jingles natalinos com repetição em loop: ***Noite Feliz*** (Modo Nota), ***All I Want for Christmas Is You*** (Modo Acorde, tríades simultâneas de 3 notas) e ***Last Christmas*** (Modo Violão, rasgueado animado nas 6 cordas). Na placa, segurar o botão do joystick por 3 s toca o jingle do modo atual.

---

## Início rápido (PowerShell 7, Windows)

```powershell
.\scripts\dev.ps1 verify                    # testes de host (GCC + ASan/UBSan), cobertura, lint e pytest
node --test web/protocol.test.js            # testes unitários do protocolo do visor web (USB + BLE)
.\scripts\dev.ps1 build                     # compila o firmware padrão (buzzer em D33 + BLE + Visor)
.\scripts\dev.ps1 speaker-build             # compila o perfil alto-falante 8 Ω em D33 (boost + oitava 0)
.\scripts\dev.ps1 sim-build                 # compila o perfil de simulação QEMU
.\scripts\dev.ps1 sim                       # executa o QEMU e verifica 0 notas presas / 0 erros
.\scripts\dev.ps1 chip-info -Port COM3      # confere chip e Flash (somente leitura)
.\scripts\dev.ps1 flash -Port COM3          # grava o firmware padrão (ou speaker-flash para falante 8 Ω)
```

Com a placa ligada, abra **[sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/)** no Chrome/Edge e clique em **Conectar USB** (desktop) ou **Conectar Bluetooth** (Android / PC com BLE compatível). Para rodar localmente: `.\scripts\dev.ps1 live-view -Port COM3`.

---

## Estrutura do repositório

| Caminho | Conteúdo |
| --- | --- |
| [`components/sevenchord_core/`](components/sevenchord_core/) | Lógica pura em C11 sem dependências de hardware (`sc_engine`, `sc_mix`, `sc_strum`, `sc_midi`, `sc_arp`, `sc_jingle`, `sc_xsel`, `sc_dir`, `sc_debounce`, `sc_hit`) |
| [`main/`](main/) | Tarefas FreeRTOS SMP, drivers GPIO/ADC1/I2S0 PDM/LEDC/I2C, transporte BLE MIDI + GATT Live View e configuração Kconfig |
| [`profiles/`](profiles/) | Perfis especializados sobre `sdkconfig.defaults` (`speaker`, `cable`, `hw`, `bench`, `qemu`) |
| [`web/`](web/) | Visor Web ao vivo (HTML/CSS/JS puro + testes `protocol.test.js`) |
| [`tests/`](tests/) | Suítes de host (`tests/host/`, cobertura ≥ 98 % linhas / ≥ 95 % ramos) e testes das ferramentas Python (`tests/tools/`) |
| [`tools/`](tools/) | Captura serial com limite de tempo, ponte local do visor, sintetizador MIDI USB e oráculo QEMU (`sim_check.py`) |
| [`docs/`](docs/) | Documentação técnica de engenharia ([`docs/engineering/`](docs/engineering/README.md)), estudo técnico do IC-31 ([`docs/estudo-ic31.md`](docs/estudo-ic31.md)) e imagens |

---

## Documentação

| Guia | Assunto |
| --- | --- |
| [**Índice de engenharia**](docs/engineering/README.md) | Visão geral da arquitetura, evidências e montagem |
| [**Arquitetura e tarefas**](docs/engineering/architecture.md) | Camadas, tarefas FreeRTOS, filas, garantias de zero notas presas e limitações conhecidas |
| [**Áudio polifônico e amplificador**](docs/engineering/audio.md) | I2S0 PDM em `D33`, perfil `speaker` e ligação do falante `8 Ω / 0,5 W` (PAM8403 / LM386 / MAX98357A) |
| [**Visor Web (USB + Bluetooth)**](docs/engineering/site.md) | Web Serial, serviço GATT Web Bluetooth, protocolo `~V1` / `~J` / `~R` e modo Violão |
| [**Hardware e pinagem**](docs/engineering/hardware-assumptions.md) | Pinagem da ESP32 DevKit V1 (30 pinos), alimentação 3,3 V e ponte CP2102 |
| [**Validação de bancada**](docs/engineering/bench-validation.md) | Medições executadas na placa e itens ainda não medidos |
| [**Guia de desenvolvimento**](DEVELOPMENT.md) | Instalação do ESP-IDF v5.5.6, driver CP2102, perfis e diagnóstico |
| [**Estudo técnico do InstaChord+ IC-31**](docs/estudo-ic31.md) | Pesquisa inicial do produto de referência, artigos e comparativo de mercado |

---

## Integrantes

| Nome completo | Matrícula |
| --- | --- |
| Pedro Henrique Pereira Santos | 232038442 |
| Carlos Henrique Brasil de Souza | 232014404 |
| Joao Marcelo Guimaraes Costa Naves | 232014709 |
| Davi Monteiro de Negreiros | 232013971 |

<details>
<summary>English summary</summary>

**SevenChord** is an ESP32 (ESP-IDF v5.5.6, C11, FreeRTOS SMP, NimBLE) electronic chord instrument inspired by the InstaChord+ IC-31. It features a hardware-independent C11 music core (≥ 98 % line / ≥ 95 % branch coverage), direct LEDC PWM audio on GPIO 33 for the passive buzzer plus a 6-voice simultaneous I2S0 PDM polyphonic profile for an amplified 8 Ω speaker, proportional volume feedback, BLE MIDI + Web Bluetooth GATT Live View (`web/`), USB MIDI mirroring, and QEMU verification with zero stuck notes.

</details>

Licença do código: **[MIT](LICENSE)** · Dependências e licenças de terceiros: **[THIRD_PARTY.md](THIRD_PARTY.md)** · Contribuição e segurança: **[CONTRIBUTING.md](CONTRIBUTING.md)** · **[SECURITY.md](SECURITY.md)**.
