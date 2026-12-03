# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/). O projeto ainda não tem versões publicadas:
as entradas agrupam o trabalho por data, e o que não foi medido ou testado na placa está dito como tal.

## [Não lançado]

### Adicionado
- **Timbre acústico de violão de nylon e palhetada ultra-suave (`sc_mix.c`, `sc_jingle.c`, `web/view.js`):** o sintetizador polifônico do firmware (`sc_mix.c`) evoluiu para síntese por dupla tabela de onda de cordas de nylon sem DC (`k_wave_pluck` → `k_wave_body`), ataque macio de `~11 ms`, amortecimento harmônico dinâmico sensível à *velocity*, decaimento natural de corda e soltura exponencial suave (`~215 ms`) que elimina cortes secos entre acordes; na palhetada (`sc_jingle.c`), cascata suave de `38 ms`/corda com curva progressiva de volume nas cordas agudas (`100 % → 58 %`); no Visor Web (`web/view.js`), o sintetizador Web Audio ganhou filtro passa-baixas dinâmico de nylon por corda, transiente suave de dedilhado (22 ms), ressonância de caixa acústica e *crossfade* contínuo entre passos.
- **Visor Web ultra-acessível (WCAG 2.2 AA/AAA), jingles no navegador e layout responsivo (`web/`):** barra de acessibilidade persistente (Tema Automático/Claro/Escuro/Alto Contraste AAA ≥ 7:1, suporte a `forced-colors`, escala de texto 100 %/125 %/150 %, Voz guia em `pt-BR` via `speechSynthesis` + `aria-live` com *debounce*, Som no site via Web Audio acústico de cordas dedilhadas, Vibração tátil e controle Reduzir movimento); **Onda sonora visual** em tempo real (`<canvas>` com pausa, WCAG 2.2.2) e cartão **Como tocar na placa** (tecla `1..7` + bússola do joystick) integrados ao palco do Teclado/Violão; indicadores não-cromáticos em todas as teclas (`1/3/5` + nome da nota) e estados para daltônicos; **Bancada interativa de 7 acordes** lado a lado com o **tocador dos 3 jingles natalinos diretamente no site** (*Noite Feliz*, *All I Want for Christmas Is You* e *Last Christmas*, com barra de progresso, loop, troca instantânea ao vivo na placa/navegador e correção do seletor sobrescrito pelo *heartbeat* de 500 ms); layout fluido e sem rolagem horizontal de `320 px` a telas desktop (`web/protocol.test.js` com 10 testes).
- **Três jingles natalinos dedicados por modo:** *Noite Feliz* exclusivo do Modo Nota (`song 0`, melodia monofônica), *All I Want for Christmas Is You* no Modo Acorde (`song 1`, tríades simultâneas de 3 notas em Sol maior com `G → Em → C → Cm → B → Am → D`) e *Last Christmas* no Modo Violão/Palhetada (`song 2`, rasgueado acústico de 6 cordas `↓` e `↑` em `C → Am → Dm → G` com animação no visor de Violão); na placa, segurar o botão do joystick toca o jingle do modo atual, e no Visor Web o seletor acompanha automaticamente o modo da placa.
- **Feedback sonoro proporcional nos botões `−` e `+`:** o retorno de volume agora acompanha o nível real em **amplitude e altura** (`440 Hz` a `1568 Hz`, bipes duplos ascendentes no `+` e descendentes no `−`), com duplo bipe grave suave no mínimo (`330 Hz`) e duplo bipe agudo firme no máximo (`1568 Hz`).
- **Acordes simultâneos polifônicos no GPIO 33 (`D33`) e perfil de alto-falante `8 Ω / 0,5 W`:** novo sintetizador puro de 6 vozes (`components/sevenchord_core/sc_mix.c`, PCM 16 bits @ 32 kHz com tabela de onda sem DC, entonação harmônica justa `5:4`/`6:5`/`3:2`, envelopes sem clique e limitador suave, validado espectralmente por Goertzel em `tests/host/test_mix.c`), driver hardware I2S0 Sigma-Delta PDM TX em `D33` (`main/sc_audio_pdm.c`, 4,096 MHz, estacionando o pino em `0 V` no silêncio) e perfil dedicado `profiles/sdkconfig.speaker` (`dev.ps1 speaker-build` / `speaker-flash`) acompanhado do guia de amplificação **PAM8403 / LM386 / MAX98357A** em `docs/engineering/audio.md`.
- **Visor Web ao vivo via USB + Web Bluetooth:** serviço GATT dedicado (`7c0d0001-...`) registrado ao lado do BLE MIDI em `main/sevenchord_ble.c` (fragmentação automática por ATT MTU e sem silenciar o áudio local quando o visor se conecta), protocolo extraído para `web/protocol.js` com testes em `web/protocol.test.js` (`node --test`), botões lado a lado **Conectar USB** e **Conectar Bluetooth** em `web/` (`https://sevenchord-visor.vercel.app/`), visualização **Violão de 6 cordas** no modo Palhetada e controle de *Noite Feliz* (tocar, parar e repetir em loop).
- **CI completo no GitHub e governança de repositório:** `.github/workflows/ci.yml` com Actions fixadas por SHA, `clang-tidy==23.1.4`, `shellcheck`, verificação de links Markdown, testes Web (`node --test`), matriz de compilação ESP-IDF v5.5.6 dos 6 perfis e simulação QEMU; `.github/workflows/release.yml`, `.github/dependabot.yml`, `.github/CODEOWNERS`, templates de *issue*, `CODE_OF_CONDUCT.md`, `SUPPORT.md`, `THIRD_PARTY.md`, reorganização de `profiles/` e `docs/imagens/` e novos guias `docs/engineering/audio.md` e `docs/engineering/site.md`.
- **Fallback LEDC aprimorado:** entonação harmônica justa (`sc_arp`), curva de duty compensada por frequência (`sc_buzzer_duty_for_hz`), resposta ao volume (`CC 7`) e passo de 55 ms / gate de 6 ms preservados sob `CONFIG_SEVENCHORD_AUDIO_LEDC_ARP`.
- Testes: sanitizers (AddressSanitizer + UndefinedBehaviorSanitizer), cobertura do núcleo (≥ 99 % das linhas, 100 % das funções, ≥ 96 % dos ramos), avisos mais rígidos (`-Wconversion`, `-Wshadow` e outros) no código do núcleo e testes em Python das ferramentas, incluindo o oráculo da simulação com controles negativos.
- Qualidade: `.clang-format`, `.clang-tidy`, `ruff`, `.editorconfig`, hook de pré-commit e as tarefas `format`, `lint`, `test-san`, `coverage`, `test-tools`, `speaker-build`, `speaker-flash` e `verify` no `scripts/dev.ps1`.
- CI do GitLab (`.gitlab-ci.yml`, em merge requests, tags e execução manual): formatação e análise estática, testes de host, sanitizers, cobertura, testes das ferramentas, builds de todos os perfis do firmware e a simulação QEMU.
- Governança: `CONTRIBUTING.md`, `SECURITY.md` e modelos de *merge request* e de *issues*.

### Corrigido
- **Afinação e driver LEDC de `45cebc45` restaurados como padrão no buzzer passivo (`D33`):** `CONFIG_SEVENCHORD_AUDIO_LEDC_ARP=y` voltou a ser o padrão de `sdkconfig.defaults` / `Kconfig.projbuild` (12-TET puro, oitava `+1`, duty base `8 %` escalado linearmente pelo volume `CC 7`, passo contínuo de `40 ms` / `gate = 0 ms`), corrigindo o sintoma de todas as notas soarem no mesmo tom quando o bitstream PDM de 4,096 MHz era aplicado diretamente no buzzer sem filtro RC nem amplificador; o Visor Web mantém destaque simultâneo das 3 notas da tríade (`sc_live_view_pitch(-1)`), e a síntese polifônica I2S0 PDM com entonação justa segue preservada em `profiles/sdkconfig.speaker` para o alto-falante `8 Ω / 0,5 W` amplificado.
- **Afinação em transições ligadas e headroom polifônico (`sc_mix`):** `retune_voices()` passou a considerar apenas vozes seguradas (`v->held`) e reajustar no `note_off`, eliminando o desvio de `−17,59 cents` na quinta quando a cauda de *release* de um acorde anterior (`C → D`) poluía a nota mais grave; adicionada normalização igual-potência suavizada (`k_poly_scale[0..6]`), reduzindo a IMD de 6 cordas no perfil `speaker` de `25,73 %` para `3,03 %` (e no buzzer de `4,32 %` para `0,01 %`), coberto por novos testes espectrais em `tests/host/test_mix.c`.
- **Modo Acorde (`SC_MODE_BUTTON`) estritamente em tríade de 3 notas simultâneas:** `sound_held()` passou a emitir `SC_CHORD_TRIAD_SIZE` (3 notas) em vez de 6 notas em duas oitavas (mantendo 6 cordas exclusivas no Modo Palhetada), `sc_audio_pdm` ganhou commit atômico por lote MIDI (`sc_buzzer_batch_begin`/`end`) para ataque simultâneo na amostra 0, e `sc_midi_tx` + Visor Web deixaram de ciclar cursor de arpejo tecla a tecla no modo polifônico.
- Corrigido aviso de narrowing (`bugprone-narrowing-conversions`) em `components/sevenchord_core/sc_xsel.c:30` e rótulo não usado em `main/sevenchord_ble.c` no perfil `bench`.
- Corrigido vazamento de mutex em `sc_buzzer_init()` caso `hw_init()` retorne erro.

### Alterado
- **Perfil `speaker` (`profiles/sdkconfig.speaker`) alinhado à afinação 12-TET de `45cebc45`:** `CONFIG_SEVENCHORD_BUZZER_JUST_INTONATION=n` e `CONFIG_SEVENCHORD_BUZZER_OCTAVE_SHIFT=1` mantêm exatamente a mesma afinação e altura do buzzer em acordes simultâneos de 3 notas na speaker amplificada (PAM8403 + `2 kΩ` + `10 nF`), reservando o arpejo/rasgueado exclusivamente para o Modo Palhetada.
- **Dependências de CI e dev atualizadas (Dependabot PRs #1–#7):** GitHub Actions atualizadas para Node.js 24 (`actions/checkout@v7.0.1`, `actions/setup-python@v7.1.0`, `actions/setup-node@v7.1.0`, `actions/upload-artifact@v7.0.2`, `actions/download-artifact@v8.0.2` com checagem de digest) e ferramentas Python em `requirements-dev.txt` atualizadas para `pytest==9.2.0` e `ruff==0.17.6`.
- `README.md` enxugado para apresentação direta do SevenChord, movendo o estudo técnico inicial do InstaChord+ IC-31 para `docs/estudo-ic31.md` e removendo anexos de enunciado/apoio fora do escopo do produto.
- Perfis secundários movidos para `profiles/sdkconfig.{bench,cable,hw,qemu,speaker}` (mantendo `sdkconfig.defaults` na raiz) e imagens de referência movidas para `docs/imagens/`.
- Base musical de 6 cordas em duas oitavas evoluída para síntese simultânea PDM de 16 bits em `D33` (mantendo o fallback LEDC e o simulador QEMU), visor web (USB + Bluetooth) e jingle *Noite Feliz*.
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

### Validado (avaliação auditiva em bancada, sem medidas acústicas)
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
