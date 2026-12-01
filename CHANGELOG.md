# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/). O projeto ainda não tem versões publicadas:
as entradas agrupam o trabalho por data, e o que não foi medido ou testado na placa está dito como tal.

## [Não lançado]

### Adicionado
- **Afinação e timbre do buzzer passivo:** entonação harmônica justa em acordes (`5:4`, `6:5`, `3:2` em `sc_arp`), curva de duty compensada por frequência (`sc_buzzer_duty_for_hz`, até 33 % nas graves e atenuação nos agudos próximos a ~2,2 kHz), resposta real do buzzer ao volume (`CC 7`) e passo de 55 ms com micro-articulação de 6 ms.
- **Visor Web ao vivo com modo Violão e controle de jingle:** página estática em `web/` (`https://sevenchord-visor.vercel.app/`) alterna automaticamente para **Violão de 6 cordas** no modo Palhetada, destaca a nota instantânea no teclado e controla o jingle **Noite Feliz** (tocar, parar e repetir em loop via protocolo USB `~J`/`~R` e `POST /jingle` em `tools/live_view.py`).
- **Governança e CI:** workflow `.github/workflows/ci.yml` (GitHub Actions com permissões mínimas), `.github/PULL_REQUEST_TEMPLATE.md`, índice `docs/engineering/README.md` (com orientação de amplificador externo futuro para o alto-falante de 8 Ω) e atualização do modelo de ameaças em `SECURITY.md`.
- **Entrega do Trabalho Final:** `docs/engineering/trabalho-final.md` com matriz de critérios (Categoria B), foto da montagem (`docs/engineering/evidencias/montagem-devkit.jpg`), sete cenários reproduzíveis e roteiro de vídeo.
- Testes: sanitizers (AddressSanitizer + UndefinedBehaviorSanitizer), cobertura do núcleo (99,4 % das linhas, 100 % das
  funções, 97,3 % dos ramos), avisos mais rígidos (`-Wconversion`, `-Wshadow` e outros) no código do núcleo e testes em
  Python das ferramentas, incluindo o oráculo da simulação com controles negativos.
- Qualidade: `.clang-format`, `.clang-tidy`, `ruff`, `.editorconfig`, hook de pré-commit e as tarefas `format`, `lint`,
  `test-san`, `coverage`, `test-tools` e `verify` no `scripts/dev.ps1`.
- CI do GitLab (`.gitlab-ci.yml`, só em merge requests, tags e execução manual porque a turma ficou sem minutos de CI): formatação e análise estática, testes de host, sanitizers, cobertura, testes das
  ferramentas, builds de todos os perfis do firmware e a simulação QEMU.
- Governança: `CONTRIBUTING.md`, `SECURITY.md` e modelos de *merge request* e de *issues*.

### Corrigido
- Corrigido vazamento de mutex em `sc_buzzer_init()` caso `hw_init()` retorne erro.

### Alterado
- Restaurada a base musical e de áudio de `45cebc45` (acordes de 6 cordas em duas oitavas e buzzer passivo acionado por LEDC PWM em frequência musical no GPIO 33, removendo a síntese I2S fixa de 48 kHz que uniformizava o tom no buzzer da montagem), mantendo o visor web, os jingles e a documentação do Trabalho Final.
- Todo o código C foi formatado com `clang-format` (somente estilo, sem mudança de comportamento).
- O oráculo da simulação passou do PowerShell para `tools/sim_check.py`, o mesmo que o CI usa.

## 2026-11-27 — Instrumento completo na bancada

### Adicionado
- **Modos de jogo:** por padrão, segurar uma tecla soa o acorde e a **direção do joystick** escolhe a variação (cima =
  normal, baixo = menor, esquerda = sustenido, direita = bemol); clique curto alterna acorde ↔ nota seca; clique longo
  entra e sai da palhetada.
- **Volume:** teto configurável (112 por padrão) e bipes de feedback no buzzer (agudo no "+", grave no "−", dois graves no limite).
- **Som no PC pelo cabo USB:** espelho serial das mensagens MIDI e `dev.ps1 pc-synth`; perfil só-cabo (`sdkconfig.cable`).
- Buzzer: toque de boot, uma oitava acima, volume reduzido (8 % de duty) e mudo enquanto um host BLE está conectado.

### Corrigido
- O buzzer estava ligado no GPIO 33 e não no 26; o padrão passou a ser o 33.
- Dois botões de volume sem GND e os botões de acorde com as pernas no sentido errado (defeitos de montagem, não de código).

### Validado (avaliação de ouvido do usuário, sem medidas)
- Teclas, joystick, direções, palhetada, volume, buzzer e som no PC.

## 2026-11-26 — Firmware do instrumento e validação em placa

### Adicionado
- Núcleo hardware-independente: acordes e cordas, palhetada, mensagens MIDI com fila que nunca descarta Note Off, motor de
  acordes, arpejador, *debounce* e *hit*; tarefas FreeRTOS, buzzer, BLE MIDI e simulação QEMU.
- Modo de bancada e telemetria de diagnóstico; ferramentas de captura serial e monitores BLE MIDI.

### Corrigido
- Notas acima de ~976 Hz falhavam no buzzer (relógio automático do LEDC); passou a usar o relógio APB.

### Conhecido
- Teste de 30 minutos contínuos **não atingido**: a placa reiniciou por brown-out na alimentação USB do notebook (maior
  trecho contínuo 15,1 min). O detector de brown-out continua ligado.
- Latência externa e folga de pilha das tarefas com os eventos novos: **não medidas**.

## 2026-11-19 — Preparação

### Adicionado
- Projeto ESP-IDF v5.5.6, integração do `espressif/ble_midi`, serviço GATT BLE-MIDI, pinagem do DevKit V1 e primeiro
  enlace com o nRF Connect.
- Estudo acadêmico (Trabalho 2) e licença MIT.
