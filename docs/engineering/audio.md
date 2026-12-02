# Áudio Local Polifônico no GPIO 33 (Buzzer Passivo e Alto-Falante `8 Ω / 0,5 W`)

O SevenChord mantém a saída de áudio físico no pino **GPIO 33 (`D33`) ↔ `GND`** (compatível com a montagem atual em protoboard sem realocar botões nem joystick) e reproduz **acordes simultâneos reais (até 6 vozes)** diretamente na ESP32.

---

## 1. Como funciona a síntese simultânea no GPIO 33

A ESP32 clássica tem DAC interno fixo nos pinos GPIO 25/26, mas o periférico **I2S0** possui um modulador **Sigma-Delta PDM TX em hardware (1 bit)** roteável por matriz de GPIO para qualquer pino de saída — incluindo o **GPIO 33 (`D33`)**.

| Etapa | Módulo | Detalhe técnico |
| --- | --- | --- |
| Sintetizador polifônico | `components/sevenchord_core/sc_mix.c` | 6 vozes simultâneas (`SC_MIX_MAX_VOICES`), PCM 16 bits mono a **32 kHz**, tabela de onda de 256 amostras (`0,72·sen(x) + 0,20·sen(2x) + 0,08·sen(3x)` com soma DC = 0) |
| Afinação harmônica | `sc_mix.c` | Entonação justa (`5:4`, `6:5`, `3:2`, `4:3`, `8:5`, `5:3`) quando 2 ou mais vozes soam juntas, eliminando o batimento da terça 12-TET; notas individuais e *Noite Feliz* usam 12-TET |
| Envelope, volume e status | `sc_mix.c` | Ataque (~4 ms) e soltura (~12 ms) sem cliques, limitador suave acima de `±24576`, canal de status prioritário (boot, modo, BLE) e bipes de volume proporcionais em intensidade e altura (`440 Hz` a `1568 Hz`) |
| Modulador PDM em hardware | `main/sc_audio_pdm.c` | I2S0 PDM TX (`I2S_PDM_TX_CLK_DEFAULT_CONFIG(32000)` → bitstream de **4,096 MHz** em `D33`, `clk = I2S_GPIO_UNUSED`), DMA em blocos de 256 amostras (8 ms), tarefa `audio_pdm` no núcleo 1 (prio 5) |
| Repouso seguro (`0 V`) | `main/sc_audio_pdm.c` | Quando todas as vozes encerram o *release*, o driver desabilita o I2S0 e estaciona `GPIO 33` em nível baixo (`0 V`), zerando corrente DC em repouso na bobina |
| Fallback legado | `main/sc_buzzer.c` | Arpejo LEDC monofônico (`CONFIG_SEVENCHORD_AUDIO_LEDC_ARP=y`), mantido como alternativa e usado no simulador QEMU (`profiles/sdkconfig.qemu`) |

---

## 2. Perfis de compilação (Buzzer vs. Alto-Falante `8 Ω / 0,5 W`)

| Perfil | Arquivo | Comando | Configuração em `D33` |
| --- | --- | --- | --- |
| **Padrão (Buzzer passivo)** | `sdkconfig.defaults` | `.\scripts\dev.ps1 build` / `flash -Port COM3` | PDM polifônico, ganho normal, `OCTAVE_SHIFT = +1` (C5–B6, faixa eficiente do buzzer), volume inicial 100 / teto 112 |
| **Alto-falante `8 Ω / 0,5 W`** | `profiles/sdkconfig.speaker` | `.\scripts\dev.ps1 speaker-build` / `speaker-flash -Port COM3` | PDM polifônico, `SEVENCHORD_SPEAKER_BOOST=y` (+6 dB com limitador suave), `OCTAVE_SHIFT = 0` (C4–B5, registro natural), volume inicial e teto 127 |
| **Só-cabo (PC Synth)** | `profiles/sdkconfig.cable` | `.\scripts\dev.ps1 cable-build` / `cable-flash -Port COM3` | BLE desligado, música local muda (mantém bipes de status), áudio pelo sintetizador do Windows via `dev.ps1 pc-synth` |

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

- **Proteção do falante (`0,5 W`):** comece com o potenciômetro do PAM8403 no mínimo e aumente gradualmente enquanto segura um acorde até atingir volume alto e limpo, sem distorção.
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
