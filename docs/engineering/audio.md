# Áudio Local Polifônico no GPIO 33 (Buzzer Passivo e Alto-Falante de 8 Ω)

O SevenChord mantém a saída de áudio físico no pino **GPIO 33 (`D33`) ↔ `GND`** (preservando `D26` / demais pinos da montagem de bancada) e reproduz **acordes simultâneos reais (até 6 vozes)** diretamente na ESP32, sem depender de celular ou PC para polifonia.

---

## 1. Como funciona a síntese simultânea no GPIO 33

A ESP32 clássica tem DAC interno fixo nos pinos GPIO 25/26, mas o periférico **I2S0** possui um modulador **Sigma-Delta PDM TX em hardware (1 bit)** roteável por matriz de GPIO para qualquer pino de saída — incluindo o **GPIO 33 (`D33`)**.

| Etapa | Módulo | Detalhe técnico |
| --- | --- | --- |
| Sintetizador polifônico | `components/sevenchord_core/sc_mix.c` | 6 vozes simultâneas (`SC_MIX_MAX_VOICES`), PCM 16 bits mono a **32 kHz**, tabela de onda de 256 amostras (`0,72·sen(x) + 0,20·sen(2x) + 0,08·sen(3x)` com soma DC = 0) |
| Afinação harmônica | `sc_mix.c` | Entonação justa (`5:4`, `6:5`, `3:2`, `4:3`, `8:5`, `5:3`) quando 2 ou mais vozes soam juntas, eliminando o batimento da terça 12-TET; notas individuais e *Noite Feliz* usam 12-TET |
| Envelope e proteção | `sc_mix.c` | Ataque (~4 ms) e soltura (~12 ms) sem cliques, limitador suave acima de `±24576` (sem saturação brusca) e canal de status (toque de boot, modo, volume, BLE) com prioridade absoluta |
| Modulador PDM em hardware | `main/sc_audio_pdm.c` | I2S0 PDM TX (`I2S_PDM_TX_CLK_DEFAULT_CONFIG(32000)` → bitstream de **4,096 MHz** em `D33`, `clk = I2S_GPIO_UNUSED`), DMA em blocos de 256 amostras (8 ms), tarefa `audio_pdm` no núcleo 1 (prio 5) |
| Repouso seguro (`0 V`) | `main/sc_audio_pdm.c` | Quando todas as vozes encerram o *release*, o driver desabilita o I2S0 e estaciona `GPIO 33` em nível baixo (`0 V`), zerando corrente DC em repouso na bobina do buzzer/falante |
| Fallback legado | `main/sc_buzzer.c` | Arpejo LEDC monofônico (`CONFIG_SEVENCHORD_AUDIO_LEDC_ARP=y`), mantido como alternativa e usado no simulador QEMU (`profiles/sdkconfig.qemu`) |

> **Por que não usar PWM de 6 bits a 48 kHz?** Em testes anteriores do repositório, um PWM de 6 bits a 48 kHz com volume inicial baixo reduzia cada voz de uma tríade a ~1–2 passos de quantização, produzindo zumbido uniforme. O modulador Sigma-Delta PDM em silício a **4,096 MHz** operando sobre PCM de **16 bits** elimina a portadora audível e preserva a separação das notas simultâneas.

---

## 2. Perfis de compilação (Buzzer vs. Alto-Falante de 8 Ω)

| Perfil | Arquivo | Comando | Configuração em `D33` |
| --- | --- | --- | --- |
| **Padrão (Buzzer passivo)** | `sdkconfig.defaults` | `.\scripts\dev.ps1 build` / `flash -Port COM3` | PDM polifônico, ganho normal, `OCTAVE_SHIFT = +1` (C5–B6, faixa eficiente do buzzer), volume inicial 100 / teto 112 |
| **Alto-falante de 8 Ω** | `profiles/sdkconfig.speaker` | `.\scripts\dev.ps1 speaker-build` / `speaker-flash -Port COM3` | PDM polifônico, `SEVENCHORD_SPEAKER_BOOST=y` (+6 dB com limitador suave), `OCTAVE_SHIFT = 0` (C4–B5, registro natural), volume inicial e teto 127 |
| **Só-cabo (PC Synth)** | `profiles/sdkconfig.cable` | `.\scripts\dev.ps1 cable-build` / `cable-flash -Port COM3` | BLE desligado, música local muda (somente bipes de status), áudio pelo sintetizador do Windows via `dev.ps1 pc-synth` |

---

## 3. Como ligar o alto-falante de 8 Ω e qual amplificador usar

Um pino GPIO da ESP32 fornece no máximo ~12–20 mA seguros em 3,3 V (`< 0,02 W` em um falante de 8 Ω). **Nunca ligue um alto-falante de 8 Ω diretamente entre D33 e GND sem resistor limitador ou amplificador**, pois a corrente excederia o limite absoluto do pino (40 mA).

### Comparativo de opções para o grupo

| Opção | Custo médio | Pinos usados | Qualidade e volume | Quando escolher |
| --- | --- | --- | --- | --- |
| **1. PAM8403 (Classe D analógico, 3 W, 5 V)** *(Recomendado para manter D33)* | R$ 5–12 | **Apenas `D33` + `VIN (5V)` + `GND`** | Alto volume limpo, zero alteração de código (`speaker-flash`) | Melhor equilíbrio custo/simplicidade preservando a pinagem atual em `D33` |
| **2. MAX98357A (Classe D I2S digital, 3 W, 5 V)** | R$ 18–30 | 3 GPIOs (`BCLK`, `LRCLK`, `DIN`) + `5V` + `GND` | Melhor fidelidade e menor ruído de fundo | Se o grupo quiser qualidade de áudio máxima e tiver 3 pinos livres (exige trocar driver de PDM para I2S padrão) |
| **3. Estágio provisório com transistor NPN (`BC547`/`2N2222`) + resistor** | ~R$ 1 | `D33` + `VIN (5V)` + `GND` | Volume moderado (mais forte que só resistor, menor fidelidade que PAM8403) | Apenas para testes imediatos na protoboard enquanto o módulo amplificador não chega |
| **4. Somente resistor em série (`220 Ω–470 Ω`) com falante 8 Ω** | ~R$ 0,10 | `D33` + `GND` | Seguro para a ESP32, porém **muito baixo** (uso apenas próximo ao ouvido) | Apenas para validar o sinal elétrico em bancada |

### Ligação recomendada com **PAM8403** em `D33` (perfil `speaker-flash`)

O filtro RC abaixo remove a portadora PDM de 4,096 MHz antes da entrada do amplificador (corte em `~15,9 kHz`) e o capacitor de acoplamento bloqueia o nível DC:

```text
ESP32 D33 ──[ R1 = 1 kΩ ]──┬──[ C2 = 1 µF a 10 µF ]──► PAM8403 L_IN (ou R_IN)
                           │
                      [ C1 = 10 nF ]
                           │
ESP32 GND ─────────────────┴─────────────────────────► PAM8403 GND (e entrada GND/⊥)

ESP32 VIN (5 V) ─────────────────────────────────────► PAM8403 +5V (use fonte/power bank estável)
PAM8403 L+ / L- ─────────────────────────────────────► Alto-falante 8 Ω (0,5 W a 3 W)
```

- Se o som ficar alto demais no PAM8403 (algumas placas vêm com ganho fixo de 24 dB e sem potenciômetro), coloque um **divisor resistivo** antes de `C2` (ex.: `R1 = 10 kΩ` em série e `R2 = 2,2 kΩ` para `GND`, reduzindo a entrada para ~0,6 Vpp, nível de linha ideal para o PAM8403).
- **Atenção à alimentação:** amplificadores de 3 W geram picos de corrente em 5 V; alimente o conjunto por **carregador 5 V / 2 A ou power bank** com cabo USB curto para evitar *brown-out* na ESP32 (mantenha o detector de *brown-out* ligado e adicione um capacitor eletrolítico de `220 µF–470 µF` no barramento de 5 V do amplificador).

### Alternativa provisória com transistor NPN (protoboard, sem módulo)

```text
ESP32 VIN (5 V) ──► [ Alto-falante 8 Ω ] ──► [ R_lim = 47 Ω (1/2 W) ] ──► Coletor (C) do 2N2222 / BC337
ESP32 D33 ────────► [ R_base = 1 kΩ ] ──────────────────────────────────► Base (B)
ESP32 GND ──────────────────────────────────────────────────────────────► Emissor (E)
```
*(Adicione um diodo `1N4148` ou `1N4007` em antiparalelo sobre o alto-falante, cátodo no 5 V, para proteger o transistor dos picos indutivos da bobina.)*
