# Áudio Local no GPIO 33 (Buzzer Passivo LEDC e Alto-Falante `8 Ω / 0,5 W` PDM)

O SevenChord mantém a saída de áudio físico no pino **GPIO 33 (`D33`) ↔ `GND`** (compatível com a montagem atual em protoboard sem realocar botões nem joystick), selecionando o backend adequado ao transdutor conectado:

- **Perfil padrão (`build` / `flash` — buzzer passivo direto em `D33 ↔ GND`):** usa **LEDC PWM em hardware** (`main/sc_buzzer.c`, relógio APB 80 MHz, 10 bits, afinação 12-TET de `45cebc45`, oitava `+1`, duty base `8 %` escalado linearmente pelo volume `CC 7`, passo contínuo de `40 ms` / `gate = 0 ms`). Um buzzer passivo sem filtro RC externo não demodula uma portadora PDM de `4,096 MHz` (ficaria preso na ressonância fixa); com LEDC cada nota soa nítida e afinada, enquanto BLE MIDI, USB `pc-synth` e Visor Web permanecem 100 % simultâneos nas 3 notas do acorde.
- **Perfil alto-falante (`speaker-build` / `speaker-flash` — `8 Ω / 0,5 W` + filtro RC + PAM8403):** usa **I2S0 Sigma-Delta PDM TX (4,096 MHz)** com o sintetizador `sc_mix.c` para **acordes simultâneos reais** diretamente na ESP32 (3 notas da tríade no modo Acorde; até 6 vozes na Palhetada).

---

## 1. Como funcionam os dois backends no GPIO 33

A ESP32 clássica tem DAC interno fixo nos pinos GPIO 25/26, então `GPIO 33` opera com dois drivers selecionáveis em Kconfig (`choice SEVENCHORD_AUDIO_BACKEND`):

| Etapa | Módulo | Detalhe técnico |
| --- | --- | --- |
| **Buzzer passivo direto (padrão)** | `main/sc_buzzer.c` + `sc_arp.c` | **LEDC PWM** (`CONFIG_SEVENCHORD_AUDIO_LEDC_ARP=y`, APB 80 MHz, 10 bits), 12-TET (`45cebc45`), oitava `+1` (`523–1976 Hz`), duty base `8 %` escalado linearmente pelo volume `CC 7`, passo contínuo `40 ms` (`gate = 0 ms`) e `0 V` no repouso |
| **Sintetizador polifônico (`speaker`)** | `components/sevenchord_core/sc_mix.c` | 6 vozes simultâneas (`SC_MIX_MAX_VOICES`), PCM 16 bits mono a **32 kHz**, tabela de onda de 256 amostras (`0,72·sen(x) + 0,20·sen(2x) + 0,08·sen(3x)` com soma DC = 0) |
| Afinação harmônica (opcional) | `sc_mix.c` | Entonação justa (`5:4`, `6:5`, `3:2`, `4:3`, `8:5`, `5:3`) disponível via `CONFIG_SEVENCHORD_BUZZER_JUST_INTONATION` quando 2 ou mais vozes soam juntas; **desligada** em `profiles/sdkconfig.speaker`, que usa 12-TET puro (ver seção 2) |
| Envelope, volume e status | `sc_mix.c` / `sc_feedback.c` | Ataque (~4 ms) e soltura (~12 ms) sem cliques no PDM, limitador suave acima de `±24576`, canal de status prioritário (boot, modo, BLE) e bipes de volume proporcionais em intensidade e altura (`440 Hz` a `1568 Hz`) em ambos os backends |
| Modulador PDM em hardware (`speaker`) | `main/sc_audio_pdm.c` | I2S0 PDM TX (`CONFIG_SEVENCHORD_AUDIO_PDM_POLY=y`, bitstream de **4,096 MHz** em `D33`, `clk = I2S_GPIO_UNUSED`), DMA em blocos de 256 amostras (8 ms), tarefa `audio_pdm` no núcleo 1 (prio 5); estaciona `GPIO 33` em `0 V` no silêncio |

---

## 2. Perfis de compilação (Buzzer vs. Alto-Falante `8 Ω / 0,5 W`)

| Perfil | Arquivo | Comando | Configuração em `D33` |
| --- | --- | --- | --- |
| **Padrão (Buzzer passivo)** | `sdkconfig.defaults` | `.\scripts\dev.ps1 build` / `flash -Port COM3` | **LEDC PWM (`45cebc45`)**, 12-TET, duty `8 %` escalado por `CC 7`, `OCTAVE_SHIFT = +1` (C5–B6), passo `40 ms` / `gate = 0 ms`, volume inicial 100 / teto 112 |
| **Alto-falante `8 Ω / 0,5 W`** | `profiles/sdkconfig.speaker` | `.\scripts\dev.ps1 speaker-build` / `speaker-flash -Port COM3` | **I2S0 PDM polifônico**, `SEVENCHORD_SPEAKER_BOOST=y` (+6 dB com limitador suave), afinação **12-TET pura** (`JUST_INTONATION=n`, igual a `45cebc45`), `OCTAVE_SHIFT = +1` (C5–B6, máxima eficiência acústica do falante de 40 mm), volume inicial e teto 127; **3 notas simultâneas** no Modo Acorde e arpejo exclusivo no Modo Palhetada |
| **Só-cabo (PC Synth)** | `profiles/sdkconfig.cable` | `.\scripts\dev.ps1 cable-build` / `cable-flash -Port COM3` | BLE desligado, LEDC apenas com bipes de status (música local muda), áudio pelo sintetizador do Windows via `dev.ps1 pc-synth` |

---

## 3. Amplificador recomendado para o alto-falante `8 Ω / 0,5 W`

Um pino GPIO da ESP32 fornece no máximo ~12–20 mA seguros em 3,3 V (`< 0,02 W` em 8 Ω). **Nunca ligue o alto-falante de 8 Ω diretamente entre `D33` e `GND`** sem resistor limitador ou amplificador.

### Comparativo para a montagem atual

| Opção | Módulo para comprar | Pinos usados na ESP32 | Componentes extras | Observação para falante `0,5 W` |
| --- | --- | --- | --- | --- |
| **1. PAM8403 5V com potenciômetro** *(Recomendado para o layout atual)* | Módulo amplificador **PAM8403 5V com potenciômetro de volume** (~R\$ 8–15) | **Apenas `D33`** + `VIN (5V)` + `GND` | `R1 = 1 kΩ`, `C1 = 10 nF` (`103`), `C2 = 1–10 µF` e eletrolítico `220–470 µF` no 5 V | Melhor escolha para a protoboard atual (não mexe em nenhum botão e já funciona com `speaker-flash`). Ajuste o potenciômetro em ~40–60 % para manter abaixo de `0,5 W` sem distorcer |
| **2. LM386 com trimpot** *(Alternativa casada em 0,5 W)* | Módulo amplificador **LM386 5V–12V** (~R\$ 6–12) | **Apenas `D33`** + `VIN (5V)` + `GND` | `R1 = 1 kΩ`, `C1 = 10 nF` | Potência natural de ~0,3–0,5 W em 5 V / 8 Ω (não queima o falante), porém menor eficiência e fidelidade que o PAM8403 |
| **3. MAX98357A (I2S digital)** *(Opcional futuro)* | Módulo **MAX98357A I2S 3W** (~R\$ 18–30) | **3 GPIOs** (`BCLK`, `LRC`, `DIN`, ex.: `D32`, `D26`, `D33`) + `5V` + `GND` | Nenhum | Som mais limpo (sem filtro RC), porém requer 3 fios extras e driver I2S padrão (`i2s_std.h`) |

### Ligação recomendada com **PAM8403 com potenciômetro** em `D33`

O filtro passa-baixas RC (`1 kΩ` + `10 nF`, corte em `~15,9 kHz`) remove a portadora PDM de 4,096 MHz antes da entrada do amplificador, e o capacitor de acoplamento bloqueia o nível DC:

```text
ESP32 D33 ──[ R1 = 1 kΩ ]──┬──[ C2 = 1 µF a 10 µF ]──► PAM8403 L_IN
                           │
                      [ C1 = 10 nF ]
                           │
ESP32 GND ─────────────────┴─────────────────────────► PAM8403 GND (entrada e alimentação)

ESP32 VIN (5 V) ───────────┬─────────────────────────► PAM8403 +5V
                      [ C3 = 220–470 µF ]
                           │
ESP32 GND ─────────────────┴─────────────────────────► GND

PAM8403 L+ / L- ─────────────────────────────────────► Alto-falante 8 Ω / 0,5 W (usar só 1 canal)
```

- **Proteção do falante (`0,5 W`) e redução de ruído de fundo (`1 kHz` USB):** comece com o potenciômetro do PAM8403 no mínimo e ajuste em torno de **15–35 %** (no perfil `speaker` o ganho digital é mais alto, permitindo deixar o potenciômetro mais baixo e derrubar o `"pi"` contínuo do USB). Resistores de `1 kΩ` a `2 kΩ` com capacitor de `10 nF` (`fc ≈ 7,96–15,9 kHz`) funcionam muito bem no filtro RC; ligar o `Power −` do PAM8403 e o `Input G` em **dois pinos `GND` separados da ESP32** (terra em estrela) reduz ainda mais o acoplamento de ruído de alimentação.
- **Alimentação:** use fonte 5 V / 2 A ou power bank com cabo USB curto para evitar *brown-out* na ESP32 durante picos simultâneos de rádio BLE e áudio; mantenha o detector de *brown-out* sempre ligado.

---

## 4. Análise de frequência, afinação e qualidade espectral (`sc_mix.c` + I2S0 PDM)

Medições executadas sobre a saída PCM real de `sc_mix_render()` (32 kHz, janela Hann de 32.768 amostras, resolução `< 0,01 Hz`) e sobre o divisor de clock I2S0 da ESP-IDF v5.5.6:

| Parâmetro medido | Resultado | Observação técnica |
| --- | --- | --- |
| Notas solo (`C5..B5`, 12 semitons) | Erro máx. **`0,0000 cents`** (`A5 = 880,000 Hz`) | 12-TET exato via acumulador de fase de 32 bits |
| Espectro harmônico (`k_wave[256]`) | `H2/H1 = 0,278` (−11,1 dB), `H3/H1 = 0,111` (−19,1 dB), `H4..H5 = 0,0000`, `|DC| < 0,01 %` | Timbre quente sem harmônicos ásperos nem nível DC |
| Clock hardware I2S0 PDM (`PLL 160 MHz`, div `4 + 15/17`) | `fs_real = 32003,01 Hz` → **`+0,16 cents`** | Inaudível (limiar humano ≈ 5–10 cents); no fallback LEDC o pior erro inteiro é `2,48 cents` em `C4` |
| Tríades com Entonação Justa (`5:4`, `6:5`, `3:2`) | Fundamental `+0,00c`, 3ªM `−13,69c`, 3ªm `+15,64c`, 5ª `+1,96c` (inclusive em transições ligadas `C → D` sem pausa) | Consonância pura sem batimento; para tocar acompanhando instrumentos 12-TET, desative `CONFIG_SEVENCHORD_BUZZER_JUST_INTONATION` |
| Headroom e intermodulação (`IMD(E−C)`) | Buzzer 3v/6v (`vol=100`): **`0,00 %`** · Buzzer 6v (`vol=112`): **`0,01 %`** · Speaker 3v (`vol=127`): **`0,32 %`** · Speaker 6v (`vol=127`): **`3,03 %`** | Escala igual-potência suavizada (`k_poly_scale[0..6]`, ~`1/√N`) elimina a saturação anterior de `25,73 %` em 6 cordas sob `speaker_boost` |
| Faixa dos 3 jingles (Buzzer `+1` oitava / Speaker `0` oitava) | Nota: `523..1397 Hz` / `262..699 Hz` · Acorde: `523..1319 Hz` / `262..659 Hz` · Violão: `523..2349 Hz` / `262..1175 Hz` | Todos dentro da região audível eficiente de ambos os transdutores |
