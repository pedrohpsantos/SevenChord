[![CI](https://github.com/pedrohpsantos/sevenchord-380/actions/workflows/ci.yml/badge.svg)](https://github.com/pedrohpsantos/sevenchord-380/actions/workflows/ci.yml)
[![ESP-IDF v5.5.6](https://img.shields.io/badge/ESP--IDF-v5.5.6-E7352C?logo=espressif&logoColor=white)](DEVELOPMENT.md)
[![Licença: MIT](https://img.shields.io/badge/Licen%C3%A7a-MIT-17362c)](LICENSE)
[![Visor Web](https://img.shields.io/badge/Visor%20Web-USB%20%2B%20Bluetooth-235347)](https://sevenchord-visor.vercel.app/)

> **SevenChord (ESP32 · ESP-IDF v5.5.6 · FreeRTOS SMP · NimBLE)** — reprodução simplificada do InstaChord+ IC-31 com **acordes simultâneos polifônicos (6 vozes via I2S PDM em `D33`)**, perfil dedicado para **alto-falante de 8 Ω**, **BLE MIDI**, **espelho MIDI por USB** e **Visor Web ao vivo (USB + Web Bluetooth)** com modo **Violão de 6 cordas** e controle do jingle ***Noite Feliz***.
>
> **Início rápido (PowerShell 7, Windows):**
> 1. `.\scripts\dev.ps1 verify` — testes de host (GCC + ASan/UBSan), cobertura do núcleo (≥ 98 % linhas / ≥ 95 % ramos), lint e testes Python.
> 2. `node --test web/protocol.test.js` — testes unitários do protocolo do visor web (USB + BLE).
> 3. `.\scripts\dev.ps1 build` (buzzer em `D33`) ou `.\scripts\dev.ps1 speaker-build` (alto-falante 8 Ω em `D33`).
> 4. `.\scripts\dev.ps1 sim-build` e `.\scripts\dev.ps1 sim` — simulação QEMU (0 notas presas).
> 5. `.\scripts\dev.ps1 flash -Port COM3` e abra [**sevenchord-visor.vercel.app**](https://sevenchord-visor.vercel.app/) (**Conectar USB** ou **Conectar Bluetooth**).
>
> | Guia | Conteúdo |
> | --- | --- |
> | [**Trabalho Final (Categoria B)**](docs/engineering/trabalho-final.md) | Matriz dos 7 critérios de nota, foto real da montagem, 7 cenários reproduzíveis e roteiro de vídeo |
> | [**Áudio Polifônico e Amplificador**](docs/engineering/audio.md) | Síntese simultânea PDM em `D33`, perfil `speaker` e guia PAM8403 / MAX98357A para falante 8 Ω |
> | [**Visor Web (USB + Bluetooth)**](docs/engineering/site.md) | Web Serial, Web Bluetooth (GATT), modo Violão e protocolo `~V1` / `~J` / `~R` |
> | [**Arquitetura e Hardware**](docs/engineering/architecture.md) | Camadas, tarefas FreeRTOS, pinagem ([`hardware-assumptions.md`](docs/engineering/hardware-assumptions.md)) e validação ([`bench-validation.md`](docs/engineering/bench-validation.md)) |
> | [**Desenvolvimento e Governança**](DEVELOPMENT.md) | Setup, perfis em [`profiles/`](profiles/), [`CONTRIBUTING.md`](CONTRIBUTING.md), [`SECURITY.md`](SECURITY.md) e [`THIRD_PARTY.md`](THIRD_PARTY.md) |
>
> <details>
> <summary>English overview</summary>
>
> **SevenChord** is an ESP32 (ESP-IDF v5.5.6, C11, FreeRTOS SMP, NimBLE) open-source musical instrument inspired by the InstaChord+ IC-31. It features hardware-independent core logic (`components/sevenchord_core`, ≥ 98 % line / ≥ 95 % branch coverage), real-time 6-voice polyphonic I2S0 PDM audio on GPIO 33 (with an 8 Ω speaker profile and PAM8403 amplifier guide), BLE MIDI + dedicated Web Bluetooth GATT Live View (`web/`), USB MIDI mirroring, and QEMU simulation with zero stuck notes.
>
> </details>
>
> *O texto acadêmico abaixo é o estudo técnico do Trabalho 2, preservado integralmente (somente os caminhos das imagens foram atualizados para `docs/imagens/`).*

---

# InstaChord+ IC-31 — estudo técnico e proposta SevenChord com ESP32

**Trabalho 2 · Fundamentos de Sistemas Embarcados (UnB/FCTE) · 2026/2**

## Integrantes

| Nome completo | Matrícula |
|---|---|
| Pedro Henrique Pereira Santos | 232038442 |
| Carlos Henrique Brasil de Souza | 232014404 |
| Joao Marcelo Guimaraes Costa Naves | 232014709 |
| Davi Monteiro de Negreiros | 232013971 |

## Como ler

Cada afirmação carrega um rótulo de origem, para separar o que está documentado do que foi deduzido ou decidido pelo grupo:

| Rótulo | Significado |
|---|---|
| **[Fato]** (ou citação numérica sem rótulo) | Informação documentada em fonte pública, com link clicável e referência completa na seção [Referências](#referências). |
| **[Inferência]** | Dedução técnica do grupo a partir de fatos documentados; não é confirmada por fonte primária. |
| **[Projeto]** | Escolha de projeto do grupo para a reprodução com ESP32; não faz parte do produto comercial. |
| **Não identificado nas fontes públicas consultadas** | O dado não apareceu após busca nas fontes listadas. Não significa que o componente ou recurso não exista. |

Convenções: as citações numéricas, como [1], são links diretos para a fonte; [A1] a [B4] são os artigos de periódico da seção 3.4. Todos os links foram abertos/testados em **2 nov. 2026** (resultado na [verificação de links](#verificação-de-links)). O produto estudado é o **InstaChord+ IC-31** (modelo anterior: IC-30). A página de componentes permitidos é a [Lista de Sensores e Atuadores](/Lista_de_Sensores.md).

## Sumário

- [3.1 Descrição do produto selecionado](#31-descrição-do-produto-selecionado)
- [3.2 Análise técnica detalhada: listagem de características](#32-análise-técnica-detalhada-listagem-de-características)
- [3.3 Proposta de reprodução com ESP32 e ESP-IDF: SevenChord](#33-proposta-de-reprodução-com-esp32-e-esp-idf-sevenchord)
- [3.4 Pesquisa bibliográfica e tecnológica](#34-pesquisa-bibliográfica-e-tecnológica)
- [3.5 Comparativo com produtos similares](#35-comparativo-com-produtos-similares)
- [Referências](#referências)
- [Verificação de links](#verificação-de-links)

## 3.1 Descrição do produto selecionado

### 3.1.1 Visão geral

O **InstaChord+ IC-31** é um instrumento musical eletrônico portátil (420 × 210 × 50 mm, 660 g) em que o músico **escolhe acordes com botões e os toca em seis pads**, com alto-falante e bateria recarregável embutidos [\[1\]][r1] [\[6\]][r6]. Em vez de partitura e posições de dedos, usa o sistema “KANTAN Music”: o acorde é escolhido por **números (graus da escala)**, de modo que a mesma digitação serve em qualquer tom [\[6\]][r6]. O fabricante é a InstaChord Inc. (Japão); a produção em massa é da JENESIS e o projeto de hardware e programa é creditado à Uda Denshi [\[6\]][r6]. O IC-31 foi lançado em 24/11/2022 [\[3\]][r3] e é vendido por ¥ 42.900 (com impostos) na loja oficial [\[7\]][r7].

**Funções principais** [\[1\]][r1] [\[2\]][r2] [\[5\]][r5] [\[6\]][r6]:

- seleção de acordes por graus, com modificadores e troca de tom;
- execução por pads em modos *Strum*, *Hit*, *Push*, *Touch* e *Button*;
- síntese interna General MIDI com 128 timbres, mais timbres personalizados e instrumentos em camadas (um tipo de instrumento em cada mão);
- saída de áudio no alto-falante, em fones e em alto-falante externo;
- MIDI por USB-C e por Bluetooth LE, usando o instrumento como controlador de DAWs e de apps;
- *looper* MIDI (firmware 2.0.0) e modo de melodia (*melody form*, firmware 1.7.0).

**Segmento de mercado e aplicações.** Instrumento eletrônico de entrada e controlador MIDI para música popular: acompanhar o canto (“tocar e cantar” no mesmo dia), aprender acordes e teoria por graus, compor e arranjar em DAW (entrada de *strum* e arpejos de violão com dinâmica) e apresentações ao vivo com o *looper* [\[6\]][r6]. Também é vendido, com *software* simplificado, como **aiwa play RX01**, versão de entrada para uso em escolas e instalações, com especificações de hardware “quase as mesmas” [\[9\]][r9] [\[10\]][r10].

### 3.1.2 Público-alvo e contexto de uso

- **Público declarado pelo fabricante:** iniciantes; pessoas que desistiram de violão ou piano; pessoas que não leem partitura; **crianças**; e pessoas com **limitações motoras nas mãos ou deficiência visual**, além de quem quer entender acordes e de produtores em DAW [\[6\]][r6].
- **Contexto de uso:** (i) *on-desk*, apoiado em uma mesa; (ii) *hold*, seguro como uma guitarra; com layout para destros e canhotos; acompanhamento do canto; uso com fones ou caixa externa; e como controlador MIDI de PC ou celular [\[6\]][r6] [\[7\]][r7].
- **Uso educacional:** a página do fabricante cita um professor universitário de educação que considera o instrumento eficaz para uma aprendizagem criativa de música [\[6\]][r6]; isso é um depoimento do fabricante, não um estudo (ver artigos de aplicação na 3.4).

### 3.1.3 Modos de execução e dinâmica

O manual descreve cinco modos de execução [\[2\]][r2]:

| Modo | Gesto no pad | Volume |
|---|---|---|
| ***Strum*** (S) | Palhetar o pad como uma guitarra | Depende do gesto (ver abaixo) |
| ***Hit*** (H) | Bater no pad como um piano | Depende do gesto |
| ***Push*** (P) | Pressionar o pad | **Varia com a força** de pressão |
| ***Touch*** (T) | Pressionar/tocar o pad | **Constante**, independe da força |
| ***Button*** (B) | Tocar apertando os botões | — |

**Variação de volume conforme o gesto.** Os pads detectam força aplicada de cima (vertical) e de lado (lateral) [\[8\]][r8]; no modo *Push* o manual afirma que a força altera o volume [\[2\]][r2]; ao usar o IC-31 como entrada MIDI, o fabricante informa que a **intensidade da execução é refletida** no MIDI enviado [\[6\]][r6]; e o firmware permite ajustar a sensibilidade por pad e o *velocity* máximo [\[5\]][r5] [\[9\]][r9]. Os pads do IC-31 foram redesenhados para tornar mais fácil variar a dinâmica [\[3\]][r3].

### 3.1.4 Formação de acordes por combinação de botões

Os botões de grau (“1” a “9”) escolhem o acorde-base do tom; **pressionar vários botões ao mesmo tempo forma acordes mais complexos** [\[2\]][r2]:

- **Sétima:** pressionar o grau e o botão “7” juntos (ex.: para G7, os botões “G” e “7”); **sexta:** botões “7” e “M7” juntos.
- **“~” (*swap*):** enquanto pressionado, troca maior por menor. **“♭”:** enquanto pressionado, abaixa todos os acordes em um semitom. Botões “♯/♭” de tom mudam a tonalidade, que aparece no display [\[2\]][r2].
- **Acordes sobre baixo (*on-chord*):** pressionar dois botões de grau; o primeiro define o baixo e o segundo o acorde [\[5\]][r5].
- **Acordes tocáveis** [\[1\]][r1]: maj, m, 7, m7, M7, mM7, 6, m6, add9, madd9, 7sus4, dim7, aug, m7-5 e *on-chords*. (A página de especificações escreve “7sus4”, a visão geral escreve “sus4” [\[6\]][r6], e o firmware 1.4.0 trocou 7sus4 por sus4 [\[5\]][r5].)

### 3.1.5 Revisões de hardware: IC-30 e IC-31

O modelo anterior é o **IC-30**. O fabricante oferece uma atualização de hardware que o torna equivalente ao **IC-31** (lançado em 24/11/2022) trocando **pads e botões** [\[3\]][r3]:

| Peça | Mudança do IC-30 para o IC-31 [\[3\]][r3] |
|---|---|
| **Pads** | Superfície de plástico (mais escorregadia), **dinâmica mais fácil de variar**, mais resistência e menos problemas de sensibilidade; em contrapartida o **som da unha ao palhetar pode ficar mais alto** |
| **Botões** | Altura e formato mais fáceis de apertar, **alturas diferentes por botão** (ajuda nas progressões, reconhecimento sem olhar e combinações como “~ + 7” e *on-chords*) |

O kit de peças custa ¥ 2.860 e a troca em fábrica ¥ 9.350 [\[3\]][r3]. O guia de desmontagem [\[8\]][r8] mostra que as placas de botões e de pads são separadas e que há diferenças internas entre o 1º e o 2º lote de fabricação. Ao comparar fotos e manuais, a revisão de hardware deve ser considerada.

### 3.1.6 Interfaces observáveis

| Interface | Descrição | Fonte |
|---|---|---|
| **6 pads** | Execução de *Strum*, *Hit*, *Push* e *Touch* | [\[6\]][r6] · [\[8\]][r8] |
| **Botões de operação** | Graus, modificadores e menus ([≡] e [○]) | [\[2\]][r2] |
| **Teclas direcionais** | Cima/baixo: timbre; esquerda/direita: tom | [\[2\]][r2] · [\[6\]][r6] |
| **Display (monitor)** | OLED; mostra tom, armadura, volume, nível de bateria e grade de acordes | [\[2\]][r2] · [\[5\]][r5] · [\[8\]][r8] |
| **Dial de energia e volume** | No painel de conexões, ao lado da entrada de fone e do USB-C | [\[2\]][r2] |
| **Alto-falante integrado** | Saída sonora direta | [\[6\]][r6] · [\[8\]][r8] |
| **Saída de áudio 3,5 mm** | Fones ou alto-falante externo | [\[1\]][r1] · [\[6\]][r6] |
| **USB-C** | Carga, USB-MIDI e atualização de firmware | [\[1\]][r1] · [\[5\]][r5] |
| **Bluetooth LE MIDI** | MIDI sem fio (iOS e Mac) | [\[1\]][r1] · [\[5\]][r5] |

### 3.1.7 Fotos e ilustrações

Direitos das imagens: **© InstaChord Inc. / fabricante**. Os arquivos foram copiados dos sites oficiais citados, **com finalidade acadêmica e atribuição de fonte**, e estão em [`docs/imagens/`](docs/imagens/). A foto da parte interna é do guia oficial de desmontagem do **IC-30**, que compartilha as placas com o IC-31 salvo as peças substituídas [\[3\]][r3] [\[8\]][r8].

**Foto 1 — Visão geral do instrumento.** Fonte: página de especificações [\[1\]][r1].

![Foto 1 — InstaChord, vista geral](docs/imagens/ic31_produto.jpg)

**Foto 2 — InstaChord+ IC-31 (botões numerados, display e pads).** Fonte: página “Sobre o InstaChord” [\[6\]][r6].

![Foto 2 — InstaChord+ IC-31](docs/imagens/ic31_loja.jpg)

**Foto 3 — Nome das partes (vista superior e painel de conexões: entrada de fone, dial de energia e volume, USB-C).** Fonte: manual oficial [\[2\]][r2].

![Foto 3 — Nome das partes](docs/imagens/ic31_partes.png)

**Foto 4 — Informações do display: tom, armadura, volume e estado de carga.** Fonte: manual oficial [\[2\]][r2].

![Foto 4 — Display](docs/imagens/ic31_display.png)

**Foto 5 — Parte interna do IC-30: placa de botões, display OLED, placa dos pads, placa principal, alto-falante e bateria.** Fonte: guia de desmontagem [\[8\]][r8].

![Foto 5 — Parte interna: placas, OLED, alto-falante e bateria](docs/imagens/ic31_interno_placas.jpg)

**Foto 6 — Os seis elementos de “borracha condutiva sensível à pressão” na placa dos pads.** Fonte: guia de desmontagem [\[8\]][r8].

![Foto 6 — Borracha condutiva sensível à pressão](docs/imagens/ic31_pad_borracha_condutiva.jpg)

### 3.1.8 Tecnologias de comunicação e controle embarcadas

- **Síntese de som:** chip SAM2695 (Dream), *wavetable* General MIDI de 64 vozes (38 com efeitos) [\[4\]][r4] [\[1\]][r1].
- **Controle:** MCU/MPU principal e sistema operacional **não identificados** (ver 3.2); firmware atualizável por USB [\[5\]][r5].
- **Comunicação:** USB-C (USB-MIDI) e Bluetooth LE MIDI [\[1\]][r1]; saída analógica de 3,5 mm.
- **Energia:** célula Li-ion 18650 de 3400 mAh, substituível, ~10 h de autonomia e ~8 h de carga [\[1\]][r1] [\[7\]][r7].

### 3.1.9 Produto comercial × reprodução com ESP32 (SevenChord)

O **joystick** usado para representar a palhetada, o **sensor de impacto/IMU** (opcional) e os **sete botões ligados a acordes maiores fixos (Dó a Si)** são **decisões de projeto do grupo para a reprodução com ESP32 (SevenChord)**, restritas à [lista de componentes disponíveis](/Lista_de_Sensores.md). **Nada disso faz parte do produto comercial**: o InstaChord usa **pads de borracha condutiva sensível à pressão** para o gesto de execução, botões de **grau** relativos ao tom, com modificadores, e um display OLED [\[2\]][r2] [\[8\]][r8]. O SevenChord não tem display nem LED. Por isso, o joystick não é descrito como parte do produto original; a proposta e suas limitações estão na seção 3.3.

## 3.2 Análise técnica detalhada: listagem de características

O InstaChord+ IC-31 tem **duas camadas de processamento que não devem ser confundidas**: o **sintetizador de som SAM2695** (Dream, França), identificado pelo fabricante e com datasheet público, e a **MCU/MPU principal de controle** (lê pads e botões, comanda o display, a conexão USB/BLE e o firmware), que **não é identificada em nenhuma fonte pública consultada**. A tabela abaixo cobre os **12 grupos e os 34 subitens** do enunciado; toda linha traz fonte clicável e, onde não houve confirmação, o texto “Não identificado nas fontes públicas consultadas” e onde se procurou.

**Figura 1 — Arquitetura documentada do IC-31.** Retângulos tracejados/rotulados “NÃO IDENTIFICADO” são lacunas das fontes públicas. As setas indicam o fluxo funcional e são **[Inferência]** do grupo; os barramentos reais não são documentados.

```mermaid
flowchart LR
  subgraph ENT["Entradas (placas documentadas em [8])"]
    PAD["Placa dos pads<br/>6 peças de borracha condutiva<br/>sensível à pressão"]
    BTN["Placa de botões<br/>botões de acorde e de operação"]
    CTL["Teclas direcionais<br/>dial de energia e volume"]
  end
  MCU["MCU principal de controle<br/>NÃO IDENTIFICADA"]
  SYN["SAM2695 (Dream)<br/>wavetable GM, 64/38 vozes<br/>DAC estéreo integrado"]
  OLED["Display OLED<br/>modelo não identificado"]
  SPK["Alto-falante integrado"]
  JACK["Saída de áudio 3,5 mm"]
  USB["USB-C<br/>carga, USB-MIDI, atualização"]
  BLE["BLE MIDI<br/>rádio NÃO IDENTIFICADO"]
  BAT["Bateria Li-ion 18650<br/>3400 mAh"]
  PAD --> MCU
  BTN --> MCU
  CTL --> MCU
  MCU -- "MIDI (canais 15 e 16)" --> SYN
  MCU --> OLED
  MCU <--> USB
  MCU <--> BLE
  SYN --> SPK
  SYN --> JACK
  BAT -. "alimentação e carga" .-> MCU
  USB -. "carga" .-> BAT
```

### 3.2.1 Tabela de características

Situação: **Confirmado** (dado documentado), **Parcial** (parte documentada, parte não identificada) ou **Não identificado**. “Buscado em” lista as fontes lidas sem encontrar o dado.

**Cobertura:** dos 34 subitens, **8 estão confirmados**, **14 parcialmente confirmados** (parte do dado é do SAM2695 ou do firmware, e a MCU principal segue sem identificação) e **12 não foram identificados** nas fontes públicas.

| Item | Característica no InstaChord+ IC-31 | Situação | Fonte |
|---|---|---|---|
| **1.1** Fabricante e modelo do chip | **Sintetizador:** SAM2695, da Dream S.A.S. (França) **[Fato]**. **MCU/MPU principal:** Não identificado nas fontes públicas consultadas. O projeto (hardware e programa) é creditado à Uda Denshi e a produção em massa à JENESIS; a serigrafia das placas na foto oficial cita “UdaDenshi”, o que não identifica o chip. | Parcial | [\[1\]][r1] · [\[4\]][r4] · [\[6\]][r6] · [\[8\]][r8] · buscado em [\[2\]][r2] [\[5\]][r5] [\[7\]][r7] e na seção [3.2.2](#322-registro-de-busca-por-certificação-e-desmontagens) |
| **1.2** Arquitetura e núcleos | **SAM2695:** *single-chip* com processador de controle MIDI (interfaces serial e paralela), síntese *wavetable* General MIDI, encapsulamento QFN48 de 6 × 6 mm **[Fato]**; a arquitetura do núcleo interno não é detalhada nas fontes consultadas. **MCU principal:** arquitetura e número de núcleos Não identificados. **[Inferência visual, baixa confiança]:** na foto oficial da placa principal há um CI maior com terminais laterais (tipo QFP), que não pode ser o SAM2695 (QFN48); a resolução impede ler a marcação. | Parcial | [\[4\]][r4] · [\[8\]][r8] · buscado em [\[1\]][r1] [\[2\]][r2] [\[5\]][r5] |
| **1.3** Frequência de clock | **SAM2695:** cristal de 9,6 MHz ou 12 MHz (pinos X1–X2; seleção por XDIV) **[Fato]**; qual cristal o produto usa é Não identificado. **MCU principal:** Não identificado. | Parcial | [\[4\]][r4] · buscado em [\[1\]][r1] [\[2\]][r2] [\[5\]][r5] |
| **1.4** Co-processadores e unidades dedicadas | **SAM2695** (separado da MCU de controle) **[Fato]**: síntese *wavetable* General MIDI com polifonia de **64 vozes sem efeitos e 38 com efeitos**; DSP de efeitos integrado (reverberação e *chorus*), efeito espacial e equalizador estéreo de 4 bandas; DAC estéreo e entrada de microfone; interfaces MIDI **serial (TTL) e paralela (barramento de 8 bits)**; 128 timbres GM e 16 canais multitímbricos. O firmware informa que a fonte interna toca os pads no canal 15 e os botões no canal 16. **[Inferência]:** a MCU comanda o SAM2695 por mensagens MIDI (serial ou paralela). FPU/aceleradores de IA: Não identificados. | Confirmado (sintetizador) | [\[4\]][r4] · [\[1\]][r1] · [\[6\]][r6] · [\[5\]][r5] |
| **2.1** RAM | **MCU principal:** tipo e capacidade Não identificados. **SAM2695:** possui RAM interna para linhas de atraso dos efeitos, capacidade não informada nas fontes consultadas. O *looper* MIDI do produto grava até 12 trilhas, sem informar a memória usada. | Parcial | [\[4\]][r4] · [\[5\]][r5] · buscado em [\[1\]][r1] [\[2\]][r2] [\[8\]][r8] |
| **2.2** ROM / Flash | **SAM2695:** dados *wavetable* CleanWave™ e firmware do sintetizador são **internos ao chip** **[Fato]**. **MCU principal:** tipo, capacidade e se interna/externa Não identificados. **[Inferência]:** como o firmware é regravável por USB e o produto guarda até 60 timbres personalizados, existe memória não volátil reprogramável (interna ou externa à MCU), de tamanho desconhecido. | Parcial | [\[4\]][r4] · [\[5\]][r5] · buscado em [\[1\]][r1] [\[2\]][r2] |
| **2.3** EEPROM | EEPROM separada ou embutida: Não identificada. O firmware persiste ajustes (ex.: dados de sensibilidade dos pads, corrigidos na v1.2.2) e timbres personalizados (até 60, desde a v1.6.0), mas o meio físico não é informado. | Não identificado | buscado em [\[1\]][r1] [\[2\]][r2] [\[5\]][r5] [\[8\]][r8] |
| **3.1** Tipo de sistema operacional | GPOS, RTOS ou *bare-metal*: Não identificado nas fontes públicas consultadas (nenhuma cita Linux, FreeRTOS ou execução sem SO). | Não identificado | buscado em [\[1\]][r1] [\[2\]][r2] [\[5\]][r5] [\[6\]][r6] [\[8\]][r8] |
| **3.2** Versão / distribuição | Não há SO identificável. O que existe é a **versão do firmware de aplicação**: de 1.1.0 (25/09/2021) a 2.0.7 (04/07/2025), exibida em três dígitos no logo ao ligar (1.1.0 aparece como “110”). | Parcial | [\[5\]][r5] |
| **4.1** Sensores | **6 pads** com uma placa própria cujos 6 pontos de contato usam **borracha condutiva sensível à pressão**; o pad detecta força **vertical e lateral** e tem sensibilidade ajustável por pad. Placa de **botões** (chaves de acorde e operação), **teclas direcionais** e **dial de energia/volume**. O firmware trata o reconhecimento do plugue de fone (v1.2.3) e o display mostra o nível da bateria. Fabricante e modelo dos sensores: Não identificados. | Parcial | [\[8\]][r8] · [\[6\]][r6] · [\[9\]][r9] · [\[2\]][r2] · [\[5\]][r5] |
| **4.2** Atuadores | **Alto-falante** integrado (peça de reposição vendida à parte), **saída de áudio de 3,5 mm** (fones ou alto-falante externo) e **display OLED**. Fabricante/modelo do alto-falante e do display: Não identificados. | Parcial | [\[6\]][r6] · [\[1\]][r1] · [\[8\]][r8] · [\[5\]][r5] |
| **4.3** Conexão com a MCU | Pads e botões ficam em **placas separadas (“Pad board” e “Button board”) ligadas por cabos** à placa principal **[Fato]**. O barramento de cada sensor (ADC, varredura, SPI, I2C) e do display: Não identificado. **[Inferência]:** a leitura dos pads é elétrica (analógica ou por varredura), já que a borracha condutiva varia a resistência com a força. | Parcial | [\[8\]][r8] · [\[4\]][r4] · buscado em [\[1\]][r1] [\[2\]][r2] |
| **5.1** Interfaces com fio | **USB-C** (carga e **USB-MIDI**, entrada e saída de MIDI) e **saída de áudio 3,5 mm**. A atualização de firmware usa cabo USB **de dados** ligado a PC Windows, Mac ou Chromebook. Barramentos internos documentados: **MIDI serial e paralelo do SAM2695**. iOS com Lightning é “não recomendado” para USB-MIDI. Controlador USB: Não identificado. | Confirmado | [\[1\]][r1] · [\[5\]][r5] · [\[4\]][r4] |
| **6.1** Interfaces sem fio | **Bluetooth LE MIDI** (compatível com iOS e Mac). A partir do firmware 2.0.0 o BLE MIDI fica ativo desde a inicialização; a v2.0.7 melhorou a estabilidade e removeu o rótulo “Beta”. Entrada BLE MIDI com dois modos: “Accurate timing” e “Low latency”. Não há Wi-Fi nem Bluetooth clássico documentados. | Confirmado | [\[1\]][r1] · [\[5\]][r5] · [\[6\]][r6] |
| **6.2** Chip/módulo de rádio e protocolos | Protocolo de aplicação: **MIDI sobre BLE**. Chip ou módulo de rádio: Não identificado nas fontes públicas consultadas (FCC: nenhuma concessão em nome de “InstaChord”; nenhum registro Giteki localizado — ver 3.2.2). | Parcial | [\[5\]][r5] · [\[1\]][r1] · [\[C1\]][rC1] · [\[C2\]][rC2] |
| **7.1** GPIO | Quantidade, tensão e pinagem: Não identificadas. Os botões, teclas e pads documentados implicam entradas digitais/analógicas, sem detalhes. | Não identificado | buscado em [\[1\]][r1] [\[2\]][r2] [\[8\]][r8] |
| **7.2** ADC / DAC | **SAM2695:** DAC estéreo com faixa dinâmica de 86 dB típica e THD+N de −75 dB típica; entrada de microfone com a mesma faixa dinâmica (codec integrado) **[Fato]**. ADC da MCU e resolução da leitura dos pads: Não identificados. | Parcial | [\[4\]][r4] · buscado em [\[1\]][r1] [\[2\]][r2] |
| **7.3** PWM | Não identificado (por exemplo, controle de brilho do display ou LEDs). | Não identificado | buscado em [\[1\]][r1] [\[2\]][r2] [\[5\]][r5] |
| **8.1** Tipo de energia | **Bateria de íons de lítio de 3400 mAh, formato 18650, substituível pelo usuário** (célula genérica; a desmontagem não é coberta pela garantia; há serviço pago de troca). Autonomia anunciada de **~10 h** e recarga de **~8 h** por **USB-C** (valores do fabricante, não medidos). | Confirmado | [\[1\]][r1] · [\[7\]][r7] · [\[6\]][r6] |
| **8.2** Gerenciamento de energia (PMIC) | Circuito de carga, regulador e proteções: Não identificados. **[Inferência]:** como o SAM2695 opera de 2,7 a 3,6 V [\[4\]][r4], há regulação até cerca de 3,3 V nominal a partir da célula 18650. | Não identificado | [\[4\]][r4] · buscado em [\[1\]][r1] [\[7\]][r7] [\[8\]][r8] |
| **8.3** Economia de energia | O firmware escurece o display após 3 min sem operação (v1.1.0). O SAM2695 tem modo *power-down* (17 µA típ., contra 18 mA típ. em operação), **recurso do componente**, sem confirmação de uso no produto. Desligamento automático: não documentado. | Parcial | [\[5\]][r5] · [\[4\]][r4] |
| **8.4** Backup de energia | Bateria ou capacitor de backup: Não identificados (a única bateria documentada é a 18650 principal). | Não identificado | buscado em [\[1\]][r1] [\[7\]][r7] [\[8\]][r8] |
| **8.5** Reset / watchdog | O SAM2695 tem pino **RST/PD** (reset e *power-down*; mantido em baixo por ≥10 ms após a energização). O firmware tem função de *reset* de ajustes (v1.4.0) e se recupera sozinho se o som parar, após 4 s sem operação (v1.2.2). *Watchdog* de hardware da MCU: Não identificado. | Parcial | [\[4\]][r4] · [\[5\]][r5] |
| **8.6** Supervisor de tensão (*brown-out*) | Supervisor de tensão ou detector de *brown-out*: Não identificado. O display indica o nível de carga (alto, baixo, carregando), sem informar o circuito de medição. | Não identificado | [\[2\]][r2] · buscado em [\[1\]][r1] [\[5\]][r5] [\[7\]][r7] |
| **9.1** Firmware e histórico | Firmware de controle com **histórico público de versões** de 1.1.0 a 2.0.7: saída USB-MIDI e menu de ajustes (1.1.0), timbres personalizados (1.2.0), *melody form* e melhorias de BLE MIDI (1.7.0), **looper MIDI** (2.0.0) e integração com o KANTAN Play core com BLE MIDI estabilizado (2.0.7). Código-fonte: Não identificado como público. | Confirmado | [\[5\]][r5] |
| **9.2** Atualização e OTA | Atualização **por cabo USB de dados**, a partir de PC (Windows, Mac ou Chromebook) com navegador **Chrome ou Edge**, em um clique, de qualquer versão para a mais recente. Atualização **OTA** (BLE ou Wi-Fi): Não identificada. O firmware do InstaChord não deve ser gravado no aiwa play (deixa de funcionar). | Confirmado (USB); OTA não identificada | [\[5\]][r5] |
| **10.1** Criptografia por hardware | Não identificado. | Não identificado | buscado em [\[1\]][r1] [\[2\]][r2] [\[4\]][r4] [\[5\]][r5] |
| **10.2** HSM / *Secure Element* | Não identificado. | Não identificado | buscado em [\[1\]][r1] [\[2\]][r2] [\[5\]][r5] [\[8\]][r8] |
| **10.3** *Secure Boot* e criptografia de Flash | Não identificados (o atualizador via navegador aceita o firmware do fabricante, mas nada informa sobre assinatura). | Não identificado | buscado em [\[5\]][r5] [\[1\]][r1] [\[2\]][r2] |
| **10.4** Outras proteções | Não identificadas (segurança do pareamento BLE incluída). | Não identificado | buscado em [\[1\]][r1] [\[2\]][r2] [\[5\]][r5] [\[6\]][r6] |
| **11.1** Armazenamento externo | Cartão SD, NAND, eMMC: Não identificados; os conectores documentados são apenas USB-C e 3,5 mm. | Não identificado | [\[1\]][r1] · buscado em [\[2\]][r2] [\[8\]][r8] |
| **12.1** Display | **OLED** (o nome do ajuste “OLED Brightness” foi renomeado “Screen Brightness” na v2.0.0 e a foto interna oficial rotula “OLED”). Exibe tonalidade e armadura de clave, volume, estado da bateria e a grade de acordes; o brilho é ajustável e escurece após 3 min. Resolução e fabricante: Não identificados. | Parcial | [\[5\]][r5] · [\[8\]][r8] · [\[2\]][r2] |
| **12.2** Botões, teclas, dial e pads | **6 pads** (força vertical e lateral); **botões de acorde por grau** e modificadores (7ª, M7, “~” alterna maior/menor, “♭” abaixa um semitom, botões de tom); **teclas direcionais** (cima/baixo troca o timbre, esquerda/direita muda o tom); botões de menu ([≡] e [○]); **dial de energia e volume**. No IC-31 os botões têm alturas diferentes por posição. | Confirmado | [\[2\]][r2] · [\[6\]][r6] · [\[3\]][r3] · [\[8\]][r8] |
| **12.3** Outras interfaces (som, apps, DAW) | Alto-falante e saída para fones; **MIDI** por USB e BLE com DAWs e apps; apps e ferramentas do ecossistema: InstaChord-i (iOS), KANTAN Play, KANTAN Chord e “Chord Sheet Writer”; o *looper* sincroniza com *clock* MIDI externo (v2.0.5). | Confirmado | [\[2\]][r2] · [\[6\]][r6] · [\[5\]][r5] |

### 3.2.2 Registro de busca por certificação e desmontagens

A rubrica pede explicitamente FCC ID, certificação japonesa (TELEC/MIC Giteki) e desmontagens (*teardowns*). Resultado do que foi feito em **2 nov. 2026**:

| Fonte / base | Busca realizada | Resultado |
|---|---|---|
| Páginas oficiais [\[1\]][r1] [\[2\]][r2] [\[5\]][r5] [\[6\]][r6] [\[7\]][r7] | MCU, memória, SO, rádio, certificações | Nenhum dado sobre MCU, memória, SO ou rádio; SAM2695 confirmado. |
| Guia oficial de desmontagem do IC-30 [\[8\]][r8] (foto interna, Foto 5 da seção 3.1) | Placas e chips visíveis | Mostra placas de botões, de pads e principal, OLED, alto-falante e bateria. A foto (1280 × 720) não permite ler a marcação dos CIs. |
| Vídeo oficial de desmontagem [\[C3\]][rC3] | Marcações dos CIs | Vídeo do procedimento mecânico de troca de botões e pads, localizado pela busca; não foi usado como fonte de identificação dos CIs (nenhuma marcação foi extraída dele). |
| FCC — Equipment Authorization System [\[C1\]][rC1] | Requerente “InstaChord”; requerente “JENESIS”; descrição “InstaChord” | “InstaChord”: **0 resultados**. “JENESIS”: 1 concessão em nome de *Jenesis Holdings Limited* (FCC ID 2ABMPGFRM-0002, 2014, 2402–2480 MHz), **anterior ao IC-30 e sem vínculo demonstrado com o produto**; descartada. Descrição “InstaChord”: 0 resultados. |
| MIC Japão — Giteki [\[C2\]][rC2] | Marca de certificação de rádio japonesa (TELEC/Giteki) | Página de busca localizada; a busca web não encontrou registro Giteki do produto. O número de certificação costuma constar na etiqueta do aparelho, que não foi inspecionada. |
| Busca web em inglês e japonês (teardown, desmontagem, certificação Giteki, CPU, microcontrolador, “InstaChord”) | *Teardowns* e certificação | Somente material do próprio fabricante; **nenhum *teardown* de terceiros** identificando CIs e nenhum registro Giteki associado ao produto. |
| aiwa play RX01 [\[9\]][r9] [\[10\]][r10] | Produto irmão | O fabricante afirma que as especificações de hardware são “quase as mesmas” do IC-31 (versão de entrada, com *software* simplificado); a documentação pública do aiwa play também não informa fabricante ou modelo da MCU. |
| Datasheet do SAM2695 [\[4\]][r4] | Memória, taxa de amostragem, DAC | O datasheet descreve ROM e RAM internas e o DAC, mas não informa a capacidade da memória *wavetable* nem a taxa de amostragem nas especificações gerais. |

### 3.2.3 Observações sobre as fontes

1. A página atual de especificações [\[1\]][r1] e a visão geral [\[6\]][r6] identificam o chip como **SAM2695**. Uma versão anterior do manual escrevia “SMS2695”; como o datasheet do fabricante do componente [\[4\]][r4] é de SAM2695, adotamos essa grafia. A página atual do manual [\[2\]][r2] não cita o chip; mantém-se a nomenclatura SAM2695, confirmada em [\[1\]][r1] e [\[4\]][r4].
2. A identificação do SAM2695 **não revela a MCU/MPU principal**. A arquitetura, a RAM, a Flash e os barramentos internos do produto permanecem em aberto; nada foi presumido a partir de uma ESP32 ou de produtos semelhantes.
3. Autonomia (~10 h), tempo de recarga (~8 h) e preço são **valores anunciados pelo fabricante**, não medições do grupo.
4. “Não identificado” significa apenas que a documentação pública consultada não forneceu o dado; **não significa que o componente ou recurso não exista**.
5. Itens marcados **[Inferência]** são deduções do grupo e podem estar errados; a inferência visual sobre o encapsulamento do CI na foto interna é de **baixa confiança**.

### 3.2.4 Tecnologias críticas

As tecnologias abaixo são aquelas sem as quais o InstaChord não seria viável como instrumento portátil, simples e barato:

1. **Síntese polifônica dedicada e de baixo consumo (SAM2695).** Entregar a síntese *wavetable* GM (64 vozes sem efeitos, 38 com efeitos, 128 timbres, 16 canais multitímbricos, DAC integrado, ~18 mA em operação) a um único chip libera a MCU de controle, que só precisa ler os controles e enviar MIDI. Sem isso, uma MCU pequena não sustentaria interpolação, *looping* e filtragem por voz em tempo real [\[4\]][r4] [\[A1\]][rA1].
2. **Sensoriamento de dinâmica nos pads.** A borracha condutiva sensível à pressão, que mede força vertical e lateral, é o que transforma o gesto de palhetar, bater ou apertar em volume e *velocity* MIDI, base dos modos *Strum*, *Hit* e *Push* [\[8\]][r8] [\[2\]][r2] [\[A2\]][rA2].
3. **Conectividade MIDI sem fio e com fio (BLE MIDI e USB-MIDI).** Permite usar o instrumento como controlador de DAWs e apps e receber *clock* para o *looper*, com modos de latência configuráveis [\[1\]][r1] [\[5\]][r5] [\[A3\]][rA3] [\[A4\]][rA4].
4. **Gerenciamento de bateria portátil.** Célula 18650 substituível, carga por USB-C e ~10 h de autonomia tornam o produto utilizável “em qualquer lugar” [\[1\]][r1] [\[7\]][r7].
5. **Firmware atualizável por navegador.** O instrumento evoluiu de 1.1.0 a 2.0.7 (looper, *melody form*, BLE MIDI) sem troca de hardware, com um atualizador de um clique [\[5\]][r5].

## 3.3 Proposta de reprodução com ESP32 e ESP-IDF: SevenChord

A proposta, chamada **SevenChord**, usa **exclusivamente uma ESP32 e os componentes da [Lista de Sensores e Atuadores](/Lista_de_Sensores.md)**. Tudo o que é escolha do grupo está marcado **[Projeto]**; nada aqui é parte do produto comercial. A proposta é um modelo conceitual: o que será de fato implementado depende de validação na bancada, e por isso a tabela 3.3.1 usa níveis conservadores. Nomes de APIs seguem a documentação do ESP-IDF citada em cada item; a I2C usa o driver novo (`driver/i2c_master.h`), presente a partir do ESP-IDF 5.2 [\[20\]][r20].

**Aparência prevista [Projeto].** Caixa compacta com **7 teclas brancas** (uma por acorde), um **joystick**, os botões **“−” e “+”** (volume) e o **liga/desliga**, além de uma grade de alto-falante que, no kit, esconde o `Buzzer Passivo`. **Não há display nem LED.**

### 3.3.1 O que se pretende reproduzir e com que nível

O SevenChord toca **sete acordes maiores fixos: Dó, Ré, Mi, Fá, Sol, Lá e Si**, um por tecla. Não há troca de tom nem modificadores (sétima, menor, bemol).

| Função do IC-31 | Reprodução proposta | Nível |
|---|---|---|
| Escolha de acorde por grau e modificadores (7, M7, “~”, “♭”, tom) [\[2\]][r2] | 7 `Botão` ligados a acordes maiores fixos (Dó a Si), **sem modificadores nem troca de tom** | Parcial |
| Modo *Strum* (palhetar) | `Joystick com 2 Eixos e 1 Botão` cruzando zonas | Parcial |
| Modo *Hit* (bater) | `Sensor de Impacto` ou `Unidade de Medição Inercial (Acelerômetro e Giroscópio)`, opcional e interno | Não reproduzida |
| Modo *Button* (tocar pelo botão) | Os próprios botões | Reproduzida |
| Modos *Push* e *Touch* (pressão contínua) | **Não há sensor de força contínua na lista** | Não reproduzida |
| Sintetizador de 128 timbres GM e 64 vozes [\[4\]][r4] | Delegado ao celular/PC por **BLE MIDI** (*Program Change* para o timbre) | Não reproduzida |
| Alto-falante | `Buzzer Passivo`, monofônico | Parcial |
| BLE MIDI [\[1\]][r1] | BLE da ESP32 com NimBLE e componente `espressif/ble_midi` | Parcial |
| USB-MIDI [\[1\]][r1] | ESP32 clássica não tem USB nativo (ver 3.3.9) | Não reproduzida |
| Display OLED [\[5\]][r5] | **Sem display** | Não reproduzida |
| Dial de volume [\[2\]][r2] | Botões `Botão` “−” e “+” enviam volume por BLE MIDI | Parcial |
| Bateria 18650 e carga USB-C [\[1\]][r1] | Nada equivalente na lista; alimentação pela USB da placa | Não reproduzida |
| *Looper* e *melody form* [\[5\]][r5] | Fora do escopo desta fase | Extensão futura |

Os níveis são conservadores de propósito: tudo o que depende de validação na bancada (gestos, latência do BLE MIDI, componente BLE MIDI ainda em versão 0.1) é tratado como não garantido, para não prometer mais do que será entregue.

### 3.3.2 Arquitetura de software (FreeRTOS no ESP-IDF)

O ESP-IDF executa a aplicação sobre uma variante SMP do FreeRTOS, com os dois núcleos da ESP32 [\[28\]][r28] [\[18\]][r18]. O princípio é: **as interrupções só registram eventos; o trabalho acontece em tarefas; as tarefas conversam por filas** (`xQueue`).

| Tarefa | Gatilho / período | Entradas | Saídas (fila) | APIs do ESP-IDF |
|---|---|---|---|---|
| `scan_buttons` | ISR de borda acorda a tarefa; `esp_timer` periódico de 1 ms faz o *debounce* (estado estável por 5 amostras) | 7 teclas de acorde, “−”, “+” e botão do joystick | `button_event_t` → `q_button` | `gpio_install_isr_service`, `gpio_isr_handler_add` [\[26\]][r26]; `esp_timer_create`/`esp_timer_start_periodic`; `xTaskNotifyFromISR` |
| `strum` | `vTaskDelayUntil` a 1 kHz (`CONFIG_FREERTOS_HZ=1000`) | Eixo Y do joystick (ADC1) | `gesture_event_t` → `q_gesture` | `adc_oneshot_new_unit`, `adc_oneshot_config_channel`, `adc_oneshot_read` [\[19\]][r19] |
| `hit` (opcional) | ISR do sensor de impacto e/ou leitura do IMU a 200–500 Hz | Sensor de Impacto; IMU por I2C | `gesture_event_t` → `q_gesture` | `gpio_isr_handler_add`; `i2c_new_master_bus`, `i2c_master_transmit_receive` [\[20\]][r20] |
| `chord_engine` | Bloqueia em um *queue set* de `q_button` e `q_gesture` | Eventos acima | `note_event_t` → `q_midi`; estado de modo e volume | Máquina de estados pura (sem dependência de hardware) |
| `midi_tx` | Bloqueia em `q_midi` | `note_event_t` | Pacotes BLE MIDI; frequência do buzzer | `esp_ble_midi_send`, `esp_ble_midi_send_multi` [\[23\]][r23]; `ledc_set_freq` [\[27\]][r27] |
| `feedback` | Eventos de conexão BLE e de troca de modo | Estado do motor e *flag* de conexão (*event group*) | Sinais sonoros curtos no buzzer | `ledc_set_freq`, `ledc_set_duty`/`ledc_update_duty` [\[27\]][r27] |
| Tarefa do *host* NimBLE | Criada pela pilha | Eventos de conexão e GATT | — | NimBLE [\[21\]][r21] |

**Regras de projeto [Projeto]**

- *ISR curtas*: marcadas com `IRAM_ATTR`, usam somente `xQueueSendFromISR`/`xTaskNotifyFromISR`; nenhuma chamada de I2C, BLE ou ADC dentro de ISR (o `adc_oneshot_read` usa *mutex* e **não deve ser usado em ISR** [\[19\]][r19]).
- *Notas nunca ficam presas*: `Note Off` não é descartado (fila separada ou reserva de espaço); *Note On* pode ser descartado sob congestionamento; ao perder a conexão BLE, o firmware zera o estado e o *host* recebe “All Notes Off” ao reconectar; cada nota tem *timeout* (temporizador do FreeRTOS) como rede de segurança.
- *Núcleos*: tarefas de sensores fixadas no núcleo 1 (`xTaskCreatePinnedToCore`); a pilha BLE fica no núcleo definido pelo Kconfig (confirmar em `idf.py menuconfig`).
- *Filas com tamanho explícito*: `q_button` 16, `q_gesture` 32, `q_midi` 64 itens (valores iniciais a ajustar na bancada).
- *Lógica pura testável*: tabela de acordes, zonas do *strum* e escalas de *velocity* ficam em um componente sem dependência de hardware, testável no PC.
- *Retorno sem tela*: como não há display nem LED, o estado é informado por sinais sonoros curtos do buzzer (1 bipe = modo *Strum*; 2 bipes = modo *Button*; bipe agudo = BLE conectado; bipe grave = desconectado).

**Figura 2 — Fluxo de dados entre tarefas e filas [Projeto].**

```mermaid
flowchart TB
  ISRB["ISR de borda (GPIO)"] --> TB["scan_buttons<br/>debounce"]
  TIM["esp_timer 1 ms"] --> TB
  TB -->|"button_event_t"| QB[("q_button")]
  ADCJ["ADC1: joystick"] --> TS["strum<br/>zonas e velocity"]
  ISRI["ISR do sensor de impacto<br/>(opcional)"] --> TH["hit<br/>IMU por I2C e pico"]
  TS -->|"gesture_event_t"| QG[("q_gesture")]
  TH -->|"gesture_event_t"| QG
  QB --> CE["chord_engine<br/>acorde, modo, volume"]
  QG --> CE
  CE -->|"note_event_t"| QM[("q_midi")]
  QM --> TX["midi_tx"]
  TX --> BLE["esp_ble_midi_send<br/>BLE MIDI"]
  TX --> BZ["buzzer (LEDC)"]
  CE --> FB["feedback<br/>bipes no buzzer"]
```

### 3.3.3 Lógica musical e de gestos **[Projeto]**

**Acordes.** Cada uma das 7 teclas toca um **acorde maior**: Dó (C), Ré (D), Mi (E), Fá (F), Sol (G), Lá (A) e Si (B). A tecla *k* (1 a 7) tem fundamental `60 + {0, 2, 4, 5, 7, 9, 11}[k-1]` (nota MIDI) e intervalos {0, 4, 7}. Não há modificadores: o IC-31 permite sétima, menor, sexta e bemol combinando botões [\[2\]][r2], e isso **não é reproduzido**. O tom é fixo.

Como o IC-31 tem 6 pads [\[8\]][r8], o motor monta 6 notas por acorde (“cordas”): `nota[i] = base + intervalo[i mod 3] + 12 · ⌊i / 3⌋`. A frequência do buzzer vem de `f = 440 · 2^((nota − 69) / 12)`.

**Modos.** O botão do joystick alterna entre **modo *Strum*** (a tecla escolhe o acorde e o joystick o toca) e **modo *Button*** (apertar a tecla toca o acorde direto).

**Palhetada (joystick).** O eixo vertical, lido em 12 bits (0–4095) [\[18\]][r18], é dividido em 6 zonas além de uma zona morta central. Cada cruzamento de zona dispara a “corda” seguinte (para baixo: das graves às agudas; para cima: ao contrário) e a **velocidade do cruzamento** define o *velocity* MIDI. A histerese evita notas repetidas por ruído; a mola do joystick “rearma” o gesto na zona morta.

```c
// Pseudocódigo ilustrativo: não foi compilado nem testado.
void strum_task(void *arg) {
    TickType_t t0 = xTaskGetTickCount();
    int last_zone = -1, last_raw = JOY_CENTER;
    int64_t last_us = esp_timer_get_time();
    for (;;) {
        int raw;
        if (adc_oneshot_read(adc1, JOY_Y_CH, &raw) != ESP_OK) {  // ex.: ESP_ERR_TIMEOUT se o ADC estiver em uso
            count_adc_error();
            vTaskDelayUntil(&t0, pdMS_TO_TICKS(1));
            continue;
        }
        raw = iir_filter(raw);
        int64_t now = esp_timer_get_time();
        int zone = in_dead_zone(raw) ? -1 : zone_of(raw);        // 0..5 ou -1 (zona morta)
        if (zone >= 0 && zone != last_zone) {
            float codes_per_ms = fabsf((float)(raw - last_raw)) / ((now - last_us) / 1000.0f);
            gesture_event_t ev = { .type = GESTURE_STRUM, .string = zone,
                                   .down = raw > last_raw, .velocity = speed_to_velocity(codes_per_ms) };
            xQueueSend(q_gesture, &ev, 0);                        // sem bloquear: perder um gesto é melhor que atrasar
        }
        last_zone = zone; last_raw = raw; last_us = now;
        vTaskDelayUntil(&t0, pdMS_TO_TICKS(1));
    }
}
```

**Dinâmica.** O *velocity* vem da velocidade do cruzamento de zonas do joystick. O `Sensor de Impacto` ou o IMU (opcional, interno) poderia gerar o *Hit*, com período refratário de ~30 ms e pico de aceleração mapeado para *velocity*; na tabela 3.3.1 isso consta como **não reproduzido** até haver validação.

**Volume e timbre.** Os botões “−” e “+” alteram o volume em passos fixos (por exemplo, de 8 em 8, entre 0 e 127) e o firmware envia o controlador MIDI nº 7 (volume do canal). O timbre é um *Program Change* fixo escolhido na inicialização; trocá-lo é feito no celular ou PC.

**BLE MIDI.** O componente `espressif/ble_midi` expõe `esp_ble_midi_profile_init`, `esp_ble_midi_send`, `esp_ble_midi_send_multi` e `esp_ble_midi_send_raw_midi` e recebe MIDI por `esp_ble_midi_register_rx_cb` [\[23\]][r23]; o serviço BLE-MIDI usa o UUID `03B80E5A-EDE8-4B33-A751-6CE34EC4C700` e a característica `7772E5DB-3868-4112-A1A9-F2669D106BF3` [\[24\]][r24]. O componente está na versão 0.1.0~2, ou seja, **pré-1.0** (ver riscos na 3.3.9).

### 3.3.4 Tabela 1 — Mapeamento sistemático (seção 3.2 → recursos da ESP32)

| Item (3.2) | No InstaChord | Equivalente na ESP32 / ESP-IDF | Diferença ou limite | Fonte |
|---|---|---|---|---|
| **1. Unidade de processamento** | SAM2695 (síntese) + MCU principal não identificada | Xtensa LX6, **dois núcleos, até 240 MHz** | Sem sintetizador *wavetable* nem DSP de efeitos: polifonia, reverberação e *chorus* ficam no *host* via BLE MIDI | [\[18\]][r18] · [\[4\]][r4] |
| **2. Memória** | RAM/Flash da MCU não identificadas; *wavetable* interna ao SAM2695 | **520 KB de SRAM** (+16 KB RTC) e **448 KB de ROM**; Flash QSPI externa ao chip, no módulo; ajustes em **NVS** no lugar de EEPROM | Não existe banco de timbres local | [\[18\]][r18] · [\[33\]][r33] |
| **3. Sistema operacional** | Não identificado | **FreeRTOS** do ESP-IDF (SMP), tick configurável (1 kHz proposto) | Escolha do grupo, não do produto | [\[28\]][r28] |
| **4. Sensores e atuadores** | 6 pads de borracha condutiva; botões; OLED; alto-falante | `Joystick`, `Botão`, `Sensor de Impacto`/IMU (opcional) e `Buzzer Passivo`; ligação por **GPIO, ADC1 de 12 bits e I2C** | Sem sensor de força contínua; buzzer monofônico; sem display | [\[18\]][r18] · [\[19\]][r19] · [\[20\]][r20] · [\[26\]][r26] |
| **5. Comunicação com fio** | USB-C (carga, USB-MIDI, atualização), 3,5 mm, MIDI interno do SAM2695 | UART e I2C disponíveis; **a ESP32 clássica não lista USB nativo no datasheet**; USB com TinyUSB e classe MIDI está documentado para a ESP32-S3 | Sem USB-MIDI na ESP32 clássica (3.3.9) | [\[18\]][r18] · [\[25\]][r25] |
| **6. Comunicação sem fio** | BLE MIDI | **Bluetooth LE** (v4.2) com **NimBLE** e `espressif/ble_midi` | Latência depende do intervalo de conexão negociado com o *host* | [\[18\]][r18] · [\[21\]][r21] · [\[23\]][r23] · [\[A3\]][rA3] |
| **7. Entrada/Saída (GPIO, ADC/DAC, PWM)** | Não identificados na MCU; DAC estéreo no SAM2695 | **GPIO** com interrupção; **ADC de 12 bits** (SAR, até 18 canais); **2 DACs de 8 bits** (não usados); **LEDC com até 16 canais PWM** (buzzer) | O DAC de 8 bits não substitui o codec do SAM2695 | [\[18\]][r18] · [\[26\]][r26] · [\[27\]][r27] |
| **8. Energia** | Li-ion 18650 3400 mAh, USB-C, ~10 h; PMIC, backup e supervisor não identificados | Alimentação pela USB da placa; **Light/Deep Sleep**; **detector de *brown-out*** (`CONFIG_ESP_BROWNOUT_DET`); ***watchdogs*** (dois grupos de temporizador e *watchdog* RTC) | Sem bateria nem carregador na lista | [\[29\]][r29] · [\[22\]][r22] · [\[30\]][r30] · [\[18\]][r18] |
| **9. Firmware e atualização** | Atualização por USB e navegador; OTA não identificada | Gravação por USB-UART da placa com `idf.py flash`; partições **OTA** do ESP-IDF como opção | OTA não é requisito (o produto não tem) | [\[34\]][r34] |
| **10. Proteção e segurança** | Não identificada | **Aceleradores AES, SHA, RSA e RNG**; ***Secure Boot v2***; ***Flash Encryption*** | Habilitar grava *eFuses* de forma **irreversível**: não ativar nas placas do kit sem planejamento | [\[18\]][r18] · [\[31\]][r31] · [\[32\]][r32] |
| **11. Armazenamento externo** | Não identificado | Não necessário; configuração em NVS | Nenhum módulo de armazenamento na lista | [\[33\]][r33] |
| **12. Interface com o usuário** | OLED, botões, teclas, dial, pads, alto-falante, MIDI | 7 `Botão` de acorde, “−” e “+” de volume, `Joystick`, `Buzzer Passivo` (sinais sonoros) e BLE MIDI | **Sem display e sem LED**; sem pads | [\[26\]][r26] · [\[27\]][r27] |

### 3.3.5 Tabela 2 — Mapeamento funcional de periféricos

Os nomes da coluna central são exatamente os da [lista de componentes](/Lista_de_Sensores.md).

| Função no InstaChord | Componente de `/Lista_de_Sensores.md` | Implementação no ESP-IDF **[Projeto]** |
|---|---|---|
| **Seleção de acordes** | 7 × `Botão` (Dó, Ré, Mi, Fá, Sol, Lá, Si) | Entradas com *pull-up* interno; `gpio_install_isr_service` e `gpio_isr_handler_add` nas teclas, com ISR que só notifica a tarefa; *debounce* por software com `esp_timer` periódico de 1 ms (5 amostras iguais). |
| **Gesto de palhetada (*Strum*)** | `Joystick com 2 Eixos e 1 Botão` | Eixo Y no ADC1 por `adc_oneshot_read` a 1 kHz; zonas com histerese e zona morta; cada cruzamento dispara a nota seguinte do acorde; *velocity* pela velocidade do cruzamento. O botão do joystick (GPIO com ISR) alterna *Strum* e *Button*. |
| **Dinâmica de impacto (*Hit*)** | `Sensor de Choque` ou `Sensor de Impacto` (ou `Unidade de Medição Inercial (Acelerômetro e Giroscópio)`), opcional e interno | Gatilho por GPIO com ISR de borda e período refratário; intensidade pelo pico de aceleração do IMU por I2C (`i2c_master_transmit_receive`). Consta como não reproduzido até validação. |
| **Volume** | 2 × `Botão` (“−” e “+”) | GPIO com ISR e *debounce*; cada toque muda o volume em um passo e envia o controlador MIDI nº 7. |
| **Retorno ao usuário (sem display nem LED)** | `Buzzer Passivo` | Sinais sonoros curtos por `ledc_set_freq` indicam modo e estado da conexão BLE. |
| **Saída sonora local** | `Buzzer Passivo` | LEDC com `ledc_set_freq` e *duty* de 50%; **monofônico**: toca a fundamental ou um arpejo rápido das notas do acorde. |
| **Saída sonora remota (polifônica)** | Nenhum componente da lista (recurso nativo da ESP32: BLE) | NimBLE com `espressif/ble_midi`: `esp_ble_midi_send`/`_send_multi` enviam as notas do acorde ao celular ou PC, que as sintetiza. |

### 3.3.6 Sugestão de pinagem **[Projeto]**

Pinos escolhidos para uma placa de desenvolvimento ESP32-WROOM-32 típica; **devem ser conferidos no datasheet [\[18\]][r18] e na placa do kit**. Evitam-se os pinos ligados à Flash (6 a 11), à UART de log/gravação (1 e 3) e os de *strapping* (0, 2, 5, 12, 15), e usam-se os de ADC1 para não competir com o ADC2. O botão liga/desliga da caixa é um interruptor de alimentação, sem GPIO.

| GPIO | Função | Observação |
|---|---|---|
| 13, 14, 4, 16, 17, 18, 19 | Teclas Dó, Ré, Mi, Fá, Sol, Lá e Si | *Pull-up* interno; ISR de borda |
| 23 | Botão “−” (volume) | *Pull-up* interno |
| 27 | Botão “+” (volume) | *Pull-up* interno |
| 25 | Botão do joystick (modo) | *Pull-up* interno |
| 34 | Joystick eixo X (ADC1) | Pino somente de entrada (reserva) |
| 35 | Joystick eixo Y (ADC1) | Pino somente de entrada |
| 39 | Sensor de Impacto (digital, opcional) | Somente entrada, sem *pull-up* interno |
| 21 / 22 | I2C SDA / SCL | IMU (opcional) |
| 26 | Buzzer Passivo por LEDC | — |

Os módulos de sensor devem ser alimentados a **3,3 V**, para que as saídas analógicas não excedam a faixa do ADC.

### 3.3.7 Diagrama de blocos

**Figura 3 — ESP32 no centro, com barramentos e componentes mapeados [Projeto].**

```mermaid
flowchart LR
  subgraph ENT["Entradas (Lista de Sensores)"]
    KEY["Botão x 7<br/>acordes Dó a Si"]
    VOL["Botão x 2<br/>volume - e +"]
    JOY["Joystick 2 eixos<br/>e 1 botão"]
    IMP["Sensor de Impacto ou IMU<br/>(opcional)"]
  end
  subgraph ESP["ESP32 - ESP-IDF e FreeRTOS"]
    GPIO["GPIO + ISR<br/>esp_timer (debounce)"]
    ADC["ADC1 oneshot<br/>12 bits"]
    I2C["I2C master"]
    CORE["Tarefas, filas<br/>e motor de acordes"]
    LEDC["LEDC (PWM)"]
    BLE["BLE: NimBLE<br/>e ble_midi"]
  end
  BUZ["Buzzer Passivo<br/>(grade do alto-falante)"]
  HOST["Celular ou PC<br/>sintetizador GM ou DAW"]
  KEY --> GPIO
  VOL --> GPIO
  JOY -->|"eixos X e Y"| ADC
  JOY -->|"botão"| GPIO
  IMP -->|"digital"| GPIO
  IMP -->|"IMU"| I2C
  GPIO --> CORE
  ADC --> CORE
  I2C --> CORE
  CORE --> LEDC
  CORE --> BLE
  LEDC --> BUZ
  BLE -. "BLE MIDI" .-> HOST
```

### 3.3.8 Dimensionamento e consistência

- **Latência.** O caminho crítico é *gesto → ADC → zona → fila → pacote BLE*; a parte BLE depende do intervalo de conexão negociado pelo *host* [\[A3\]][rA3], então a latência fim a fim **deve ser medida**, não presumida. **Meta a validar [Projeto]:** até 30 ms entre o cruzamento de zona e o envio do pacote, medida com um GPIO de depuração e analisador lógico ou osciloscópio.
- **Consistência.** Cada gesto gera eventos com ordem preservada por fila; o motor é a única tarefa que altera o estado de acorde, evitando condições de corrida.
- **Reprodutibilidade de tempo.** Amostragem a 1 kHz exige `CONFIG_FREERTOS_HZ=1000`; com o padrão do ESP-IDF a resolução de `vTaskDelayUntil` seria menor.

### 3.3.9 Limitações e desafios esperados

1. **Ausência de alto-falante, amplificador e sintetizador polifônico (SAM2695) no kit.** O `Buzzer Passivo` é **monofônico** e só serve de retorno local (nota única ou arpejo rápido). A **polifonia real depende do envio de pacotes BLE MIDI** para um celular ou para uma DAW no computador, que sintetiza o som; sem esse *host*, o instrumento não soa como o original. Reverberação, *chorus* e os 128 timbres GM [\[4\]][r4] também ficam no *host*.
2. **USB-MIDI nativo.** A **ESP32 clássica (ESP32-WROOM-32) não possui periférico USB OTG nativo**: o datasheet [\[18\]][r18] não lista USB entre os periféricos, e o suporte a USB com TinyUSB e classe MIDI está documentado para a **ESP32-S3** [\[25\]][r25]. **[Inferência]:** nas placas de desenvolvimento usuais, a porta USB liga-se a um conversor USB-UART (como CP2102 ou CH340), só para gravar e depurar; confirmar na placa do kit. As alternativas são: **BLE MIDI** (escolha desta proposta), **MIDI por UART** (31250 baud, que exigiria um circuito de interface MIDI fora da lista de componentes) ou **migrar para a ESP32-S3** (ou S2, a conferir na documentação) com TinyUSB, se o professor aceitar outro chip da família.
3. **Ergonomia e resolução dos sensores.** Os pads do IC-31 são 6 elementos de borracha condutiva que medem **força vertical e lateral de forma contínua**, com sensibilidade ajustável por pad [\[8\]][r8] [\[9\]][r9]. O `Joystick com 2 Eixos e 1 Botão` tem **2 eixos analógicos de 12 bits**, retorno por mola, e não mede pressão nem distingue 6 pads simultâneos. Logo, *Push* e *Touch* (pressão contínua) não são reproduzíveis, o *velocity* é uma aproximação (por cautela, o *Hit* também consta como “Não reproduzida” na tabela 3.3.1 até haver validação) e o gesto tem outra ergonomia (mão em um joystick, não dedos sobre pads).
4. **Repertório limitado.** Só há **sete acordes maiores fixos (Dó a Si), sem menores, sétimas ou troca de tom**. Músicas que usam acordes menores (como Lá menor) ou outros tons **não podem ser tocadas com fidelidade**; o IC-31 cobre isso com modificadores e troca de tom [\[2\]][r2].
5. **Sem display e sem LED.** Não há retorno visual de acorde, modo, volume ou conexão; o estado é indicado só por bipes do buzzer, que são mais difíceis de interpretar, sobretudo com som ambiente.
6. **Latência e *jitter* do BLE MIDI.** Dependem do *host*; o IC-31 declara suporte a iOS e Mac [\[1\]][r1], e o desempenho em outros sistemas deve ser validado.
7. **Ruído e não linearidade do ADC.** Exigem filtragem, calibração e uso do ADC1; o ADC2 é compartilhado com o Wi-Fi [\[19\]][r19] (o Wi-Fi não será usado).
8. **Maturidade do componente BLE MIDI.** O `espressif/ble_midi` está em 0.1.0~2 [\[23\]][r23]; o plano de contingência é implementar o serviço GATT BLE-MIDI diretamente sobre o NimBLE [\[21\]][r21] com os UUIDs de [\[24\]][r24].
9. **Energia e portabilidade.** Sem bateria, carregador ou gerenciamento de energia na lista, a reprodução funciona ligada à USB ou a um carregador portátil; PMIC, backup e supervisor de tensão do produto não são reproduzidos (só o *brown-out* e os *watchdogs* internos da ESP32).
10. **Segurança.** O produto não documenta mecanismos de segurança; na ESP32, *Secure Boot* e *Flash Encryption* são opcionais e irreversíveis, e não serão habilitados nesta fase.

### 3.3.10 Áudio por amostras: armazenamento, *bitrate* e memória **[Projeto]**

Esta alternativa **não é a escolha principal** da proposta, que delega o som ao *host* por BLE MIDI (ver 3.3.9). Ela só se aplica se o grupo decidir tocar amostras localmente, o que exigiria uma interface de saída de áudio e amplificação que **não constam na [lista de componentes](/Lista_de_Sensores.md)** (o `Buzzer Passivo` é monofônico).

Se a reprodução usar arquivos de áudio, um codec com menor *bitrate* reduz o espaço de armazenamento, mas **não reduz automaticamente a memória necessária para áudio descomprimido**: em PCM, a taxa depende da frequência de amostragem, da profundidade de bits e do número de canais. Reproduzir em blocos limita a RAM ocupada de cada vez.

**Figura 4 — Fluxo ilustrativo para reprodução baseada em amostras.**

```mermaid
flowchart LR
    W["Áudio original, por exemplo WAV/PCM"] --> C["Codificação com perdas: codec e bitrate a escolher"]
    C --> F["Arquivo comprimido: menor espaço de armazenamento"]
    F --> L["Leitura em blocos"]
    L --> X["Decodificação para PCM"]
    X --> R["Buffer PCM na RAM<br/>tamanho limitado ao bloco"]
    R --> O["Saída de áudio"]
```

O codec ainda não foi escolhido; formatos com perdas devem ser avaliados por escuta com os timbres do projeto. Se o grupo sintetizar as notas em tempo real em vez de armazenar amostras, essa etapa de compressão não se aplica.

Para PCM sem compressão, a taxa de dados é `frequência de amostragem × bits por amostra × número de canais`. Por exemplo, áudio estéreo a 44,1 kHz e 16 bits ocupa 1.411.200 bit/s (cerca de 176,4 kB/s) antes de qualquer compressão. O espaço de um arquivo comprimido depende do *bitrate* e da duração; a RAM de reprodução depende também da forma como o áudio é decodificado e armazenado em *buffers*. Para referência, a ESP32 tem 520 KB de SRAM [\[18\]][r18].

### 3.3.11 Validação e critérios de aceitação para o trabalho final **[Projeto]**

- **Comandos:** `idf.py set-target esp32`, `idf.py menuconfig` (ajustar `CONFIG_FREERTOS_HZ`, BLE/NimBLE), `idf.py build` e `idf.py -p <porta> flash monitor`.
- **Critérios de validação (objetivos a verificar, não resultados garantidos):** (a) as 7 teclas geram os acordes maiores esperados, de Dó a Si (testes no PC da lógica pura de acordes); (b) nenhuma nota presa em 30 min de uso contínuo e após desconexão/reconexão BLE; (c) latência de palhetada medida e registrada, comparada com a meta a validar da 3.3.8; (d) o celular ou PC reconhece o dispositivo como BLE MIDI e toca o acorde com *Program Change* e volume ajustável por “−” e “+”; (e) o buzzer sinaliza o modo e o estado da conexão.
- **Riscos principais:** ruído do ADC, versão pré-1.0 do componente BLE MIDI, diferença de comportamento do BLE MIDI entre sistemas operacionais e repertório limitado a acordes maiores.

### 3.3.12 Plano de demonstração **[Projeto]**

1. **Preparação (véspera):** carregar o celular ou PC, instalar um aplicativo sintetizador General MIDI ou uma DAW compatível com BLE MIDI, levar cabo USB e carregador portátil, e gravar o firmware com `idf.py -p <porta> flash`.
2. **Ligação:** alimentar a ESP32 pela USB e ligar o aparelho; o buzzer emite o bipe de “BLE desconectado”.
3. **Pareamento:** conectar o celular ou PC ao dispositivo BLE MIDI; o buzzer emite o bipe de “BLE conectado”.
4. **Modo *Button*:** apertar cada uma das 7 teclas (Dó a Si) e mostrar o acorde tocando no celular/PC e, ao mesmo tempo, o arpejo no buzzer.
5. **Modo *Strum*:** apertar o botão do joystick, escolher um acorde e palhetar com o joystick para cima e para baixo.
6. **Volume:** usar “−” e “+” e mostrar a mudança no celular/PC.
7. **Plano B:** se o BLE MIDI falhar, demonstrar só o buzzer (acorde em arpejo) e exibir um vídeo curto de uma execução anterior com o celular.

### 3.3.13 Extensões com componentes adicionais **[Projeto]**

A proposta principal **respeita a lista de componentes**. Caso a disciplina permita comprar itens extras, as mudanças mais úteis seriam as abaixo; cada uma exigiria confirmar com o professor, pois sai da regra de usar apenas a lista.

| Extensão | O que muda | Observação |
|---|---|---|
| Módulo amplificador de áudio com DAC por I2S e alto-falante | Som local de melhor qualidade, sem depender do celular | Exigiria síntese ou reprodução de amostras na ESP32 (ver 3.3.10); a polifonia seria limitada pela CPU |
| Sensor de força resistivo | Permitiria *Push* e *Touch* (pressão contínua) | Leitura pelo ADC1; mudaria o nível dessas funções na tabela 3.3.1 |
| ESP32-S3 no lugar da ESP32 clássica | USB-MIDI nativo com TinyUSB [\[25\]][r25] | Ver limitação 2 da 3.3.9 |
| Display OLED ou LED RGB | Retorno visual de acorde, modo e conexão | Da própria lista: removidos desta versão por decisão do grupo |

## 3.4 Pesquisa bibliográfica e tecnológica

Foram selecionados **8 artigos publicados em periódicos (*journals*)**, sem artigos de conferência, *proceedings* ou *preprints*. Para cada um, o tipo `journal-article`, o periódico, o volume/número e o DOI foram conferidos na API pública do Crossref, e a página do artigo foi aberta em **2 nov. 2026** (status HTTP na [verificação de links](#verificação-de-links)). **Nenhum PDF foi baixado ou versionado**: o repositório contém apenas links.

| Grupo | Ref. | Artigo (periódico, ano) | Tecnologia / aplicação coberta |
|---|---|---|---|
| A — tecnologias | [A1](#a1) | Projeto de sintetizador *wavetable* com *pipeline* (IEEE Trans. Consumer Electronics, 1997) | Síntese wavetable polifônica (SAM2695) |
| A — tecnologias | [A2](#a2) | Sensor tátil de borracha condutiva sensível à pressão (IEEE Sensors Journal, 2004) | Sensoriamento de força nos pads |
| A — tecnologias | [A3](#a3) | Visão geral e avaliação do Bluetooth Low Energy (Sensors, 2012) | BLE (base do BLE MIDI) |
| A — tecnologias | [A4](#a4) | Ocultação de perda de pacotes para *streaming* MIDI de baixa latência (JAES, 2023) | MIDI sem fio/em rede, latência |
| B — aplicação | [B1](#b1) | Instrumentos musicais digitais acessíveis — revisão (Multimodal Technologies and Interaction, 2019) | ADMIs e prática musical inclusiva |
| B — aplicação | [B2](#b2) | ADMIs de mãos livres: arcabouço e desafios (IEEE Access, 2020) | Interfaces para limitações motoras |
| B — aplicação | [B3](#b3) | ADMIs em rede com assistentes de escola de educação especial (Frontiers in Computer Science, 2023) | Música colaborativa e inclusão |
| B — aplicação | [B4](#b4) | Sistema de guitarra com realidade aumentada para aprendizado (Frontiers in Psychology, 2014) | Aprendizado de acordes assistido |

### Grupo A — tecnologias que viabilizam o produto

<a id="a1"></a>

#### A1 — Sintetizador musical *wavetable* em *pipeline*

- **Título completo:** Design of a pipelined music synthesizer based on the wavetable method
- **Autores:** Min-Ho Hyun; Jong-Hyun Na; Sun-Young Hwang
- **Ano:** 1997
- **Periódico:** IEEE Transactions on Consumer Electronics (ISSN 0098-3063)
- **Volume / número / páginas:** v. 43, n. 3, p. 605–613
- **DOI:** [10.1109/30.628683](https://doi.org/10.1109/30.628683)
- **Link da página oficial (IEEE Xplore):** <https://ieeexplore.ieee.org/document/628683> · **PDF (acesso institucional CAPES/IEEE):** <https://ieeexplore.ieee.org/stamp/stamp.jsp?tp=&arnumber=628683>

**Resumo.** O artigo projeta o SWS-64, um sintetizador baseado no método *wavetable*: as formas de onda são geradas por amostragem, repetição (*looping*) e filtragem de dados de som de instrumentos armazenados, a partir de mensagens MIDI. Com uma arquitetura em *pipeline* de 3 estágios, o projeto passa de 32 para 64 vozes de polifonia e é verificado em um modelo em C e em VHDL; a simulação pós-*layout* indica operação a 33,9 MHz no pior caso. **Relação com o InstaChord:** o SAM2695 do IC-31 é um sintetizador *wavetable* General MIDI com 64 vozes sem efeitos [\[4\]][r4]; o artigo mostra por que essa tarefa (interpolação, *looping* e filtragem por voz em tempo real) é entregue a hardware dedicado em vez da MCU de controle. Não afirmamos que o SAM2695 use a microarquitetura do artigo. **Aplicação embarcada:** síntese em hardware dedicado, de baixo clock, comandado por MIDI — o que justifica, na proposta com ESP32, delegar a polifonia a um sintetizador externo via BLE MIDI.

<a id="a2"></a>

#### A2 — Sensor tátil de borracha condutiva sensível à pressão

- **Título completo:** A Tactile Sensor Sheet Using Pressure Conductive Rubber With Electrical-Wires Stitched Method
- **Autores:** M. Shimojo; A. Namiki; M. Ishikawa; R. Makino; K. Mabuchi
- **Ano:** 2004
- **Periódico:** IEEE Sensors Journal (ISSN 1530-437X)
- **Volume / número / páginas:** v. 4, n. 5, p. 589–596
- **DOI:** [10.1109/JSEN.2004.833152](https://doi.org/10.1109/JSEN.2004.833152)
- **Link da página oficial (IEEE Xplore):** <https://ieeexplore.ieee.org/document/1331366> · **PDF (acesso institucional CAPES/IEEE):** <https://ieeexplore.ieee.org/stamp/stamp.jsp?tp=&arnumber=1331366>

**Resumo.** O artigo apresenta um sensor tátil fino e flexível, feito de borracha condutiva sensível à pressão com fios elétricos costurados, em estrutura compósita de camada única e durável. São descritos a estrutura do sensor, o circuito elétrico, as características e o sistema de controle, validados com uma mão robótica de quatro dedos que agarra uma esfera e um cilindro. **Relação com o InstaChord:** o guia oficial de desmontagem mostra, na placa dos pads, seis peças de “borracha condutiva sensível à pressão” e informa que o pad detecta força vertical e lateral [\[8\]][r8]; o artigo é uma referência acadêmica da mesma classe de material, sem que se afirme que o IC-31 use a técnica de fios costurados. **Aplicação embarcada:** a leitura é elétrica (varredura ou ADC); na ESP32, o ADC de 12 bits [\[18\]][r18] permite ler sensores resistivos de força, mas esse tipo de sensor não consta na lista de componentes do kit (ver limitações na 3.3).

<a id="a3"></a>

#### A3 — Bluetooth Low Energy: visão geral e avaliação

- **Título completo:** Overview and Evaluation of Bluetooth Low Energy: An Emerging Low-Power Wireless Technology
- **Autores:** Carles Gomez; Joaquim Oller; Josep Paradells
- **Ano:** 2012
- **Periódico:** Sensors (MDPI) (ISSN 1424-8220)
- **Volume / número / páginas:** v. 12, n. 9, p. 11734–11753
- **DOI:** [10.3390/s120911734](https://doi.org/10.3390/s120911734)
- **Link da página oficial:** <https://www.mdpi.com/1424-8220/12/9/11734> · **PDF (acesso aberto):** <https://www.mdpi.com/1424-8220/12/9/11734/pdf>

**Resumo.** O artigo descreve as principais características do BLE e investiga o impacto de parâmetros críticos no desempenho. O BLE é um compromisso entre consumo, latência, tamanho da piconet e vazão, que depende sobretudo de `connInterval` e `connSlaveLatency`. Segundo os resultados teóricos, uma bateria de célula-moeda sustenta um dispositivo BLE de 2,0 dias a 14,1 anos, e a latência mínima para obter uma leitura de sensor é de 676 µs, podendo crescer até três ordens de grandeza sob alta taxa de erro de bit. **Relação com o InstaChord:** o BLE MIDI do IC-31 [\[1\]][r1] é MIDI transportado sobre BLE, portanto herda esses compromissos entre latência e energia (o firmware do IC-31 chega a oferecer dois modos de entrada BLE MIDI, “Accurate timing” e “Low latency” [\[5\]][r5]). **Aplicação embarcada:** a ESP32 implementa BLE [\[18\]][r18]; a escolha do intervalo de conexão é o parâmetro de projeto que equilibra latência de nota e consumo.

<a id="a4"></a>

#### A4 — Ocultação de perda de pacotes em *streaming* MIDI de baixa latência

- **Título completo:** Assessment of Recovery Journal-Based Packet Loss Concealment Techniques for Low-Latency MIDI Streaming
- **Autores:** Leonardo Severi; Antonio Cuccarese; Andrea Bianco; Cristina Rottondi
- **Ano:** 2023
- **Periódico:** Journal of the Audio Engineering Society (ISSN 1549-4950)
- **Volume / número:** v. 71, n. 12
- **DOI:** [10.17743/jaes.2022.0115](https://doi.org/10.17743/jaes.2022.0115)
- **Link da página oficial (AES E-Library):** <https://www.aes.org/e-lib/browse.cfm?elib=22349>

**Resumo.** Em apresentações musicais em rede, a ocultação de perda de pacotes (*Packet Loss Concealment*, PLC) em tempo real é essencial quando partes do áudio se perdem ou chegam atrasadas em *streaming* de baixa latência. O artigo propõe um método de PLC de laço aberto específico para dados MIDI e o compara com um *benchmark* de laço fechado (baseado em diário de recuperação) em eficácia de recuperação e sobrecarga de comunicação, além de propor implementações que reduzem a carga computacional. O laço aberto alcança desempenho semelhante ao fechado com menos operações no transmissor. **Relação com o InstaChord:** BLE MIDI e USB-MIDI [\[1\]][r1] podem atrasar ou perder pacotes; no instrumento, o efeito audível seria nota presa ou ausente. **Aplicação embarcada:** o custo computacional no lado do transmissor é relevante para uma ESP32 que também lê sensores; **[Inferência]** na proposta, tratar perda de *Note Off* (por exemplo, com *timeout* de nota e “All Notes Off”) é uma defesa leve inspirada nessa preocupação.

### Grupo B — aplicação/uso do produto e de sua categoria

<a id="b1"></a>

#### B1 — Instrumentos musicais digitais acessíveis (ADMIs): revisão

- **Título completo:** Accessible Digital Musical Instruments—A Review of Musical Interfaces in Inclusive Music Practice
- **Autor:** Emma Frid
- **Ano:** 2019
- **Periódico:** Multimodal Technologies and Interaction (MDPI) (ISSN 2414-4088)
- **Volume / número / artigo:** v. 3, n. 3, art. 57
- **DOI:** [10.3390/mti3030057](https://doi.org/10.3390/mti3030057)
- **Link da página oficial:** <https://www.mdpi.com/2414-4088/3/3/57> · **PDF (acesso aberto):** <https://www.mdpi.com/2414-4088/3/3/57/pdf>

**Resumo.** Revisão sistemática de 113 publicações sobre instrumentos musicais digitais acessíveis (ADMIs) em prática musical inclusiva, com 83 instrumentos e dez tipos de interface de controle (controladores tangíveis, sem toque, interfaces cérebro–computador, instrumentos adaptados, vestíveis, de boca, de olhar, de tela sensível ao toque etc.). A maioria dos ADMIs é de controladores tangíveis/físicos, e apenas 14,5% incorporam *feedback* vibrotátil. Os aspectos apontados como importantes são adaptabilidade e personalização, participação do usuário, prototipagem iterativa e equipes interdisciplinares. **Relação com o InstaChord:** o produto é um controlador tangível que simplifica o acesso a acordes para iniciantes, crianças e pessoas com dificuldade nas mãos [\[6\]][r6], exatamente o foco da revisão. **Aplicação embarcada:** o artigo orienta a escolha de sensores e mapeamentos; na proposta, o conjunto de botões e joystick é um ADMI tangível simples, e a revisão sustenta a personalização (ex.: sensibilidade e mapeamento ajustáveis).

<a id="b2"></a>

#### B2 — ADMIs de mãos livres: arcabouço conceitual, desafios e perspectivas

- **Título completo:** Hands-Free Accessible Digital Musical Instruments: Conceptual Framework, Challenges, and Perspectives
- **Autores:** Nicola Davanzo; Federico Avanzini
- **Ano:** 2020
- **Periódico:** IEEE Access (ISSN 2169-3536)
- **Volume / páginas:** v. 8, p. 163975–163995
- **DOI:** [10.1109/ACCESS.2020.3019978](https://doi.org/10.1109/ACCESS.2020.3019978)
- **Link da página oficial (IEEE Xplore):** <https://ieeexplore.ieee.org/document/9179732> · **PDF (acesso aberto, IEEE Access):** <https://ieeexplore.ieee.org/stamp/stamp.jsp?tp=&arnumber=9179732>

**Resumo.** O trabalho trata de instrumentos para pessoas que não podem usar os membros, para quem a voz e poucos instrumentos tradicionais eram a única via de expressão musical. Propõe um arcabouço modular e adaptável para projetar ADMIs para intérpretes com deficiência motora, analisa os canais de interação disponíveis do pescoço para cima (cabeça, boca, olhos, cérebro) e faz um levantamento sistemático de instrumentos já desenvolvidos: escolhas de projeto, canais físicos e sensores, estratégias de mapeamento, interface do intérprete e *feedback*. **Relação com o InstaChord:** o produto exige as duas mãos (embora com poucos dedos) [\[6\]][r6]; o artigo mostra o caso mais extremo da mesma motivação e como sensores e mapeamentos podem ser trocados. **Aplicação embarcada:** sensores, mapeamento e *feedback* multissensorial são decisões de sistema embarcado; **[Inferência]** o joystick da proposta poderia ser substituído por outro sensor de entrada sem alterar a lógica de acordes.

<a id="b3"></a>

#### B3 — Música colaborativa com ADMIs em rede em educação especial

- **Título completo:** Collaborative music-making: special educational needs school assistants as facilitators in performances with accessible digital musical instruments
- **Autores:** Hans Lindetorp; Maria Svahn; Josefine Hölling; Kjetil Falkenberg; Emma Frid
- **Ano:** 2023
- **Periódico:** Frontiers in Computer Science (ISSN 2624-9898)
- **Volume / artigo:** v. 5, art. 1165442
- **DOI:** [10.3389/fcomp.2023.1165442](https://doi.org/10.3389/fcomp.2023.1165442)
- **Link da página oficial:** <https://www.frontiersin.org/articles/10.3389/fcomp.2023.1165442/full> · **PDF (acesso aberto):** <https://www.frontiersin.org/articles/10.3389/fcomp.2023.1165442/pdf>

**Resumo.** Os autores projetaram um sistema, embutido em ADMIs previamente testados, para reunir assistentes, estudantes com deficiências de aprendizagem profundas e múltiplas (PMLD) e um músico profissional tocando juntos. Em um *workshop*, o sistema foi avaliado de forma quantitativa e qualitativa: os sons dos ADMIs somaram-se ao contexto musical sem “erros” que prejudicassem a música, embora os assistentes relatassem divisão de atenção entre tarefas e insegurança sobre a própria contribuição. O estudo mostra como um sistema de ADMIs em rede e sincronizados pode incluir assistentes como facilitadores. **Relação com o InstaChord:** instrumentos que mantêm a música “dentro da tonalidade” (como a seleção de acordes por graus do IC-31 [\[2\]][r2]) reduzem erros audíveis; e o IC-31 também sincroniza seu *looper* a *clock* MIDI externo [\[5\]][r5], ideia análoga de sincronismo entre dispositivos. **Aplicação embarcada:** rede e sincronização de dispositivos musicais embarcados em contexto escolar.

<a id="b4"></a>

#### B4 — Guitarra com realidade aumentada para aprendizado

- **Título completo:** Shifting the paradigm of music instruction: implications of embodiment stemming from an augmented reality guitar learning system
- **Autores:** Joseph R. Keebler; Travis J. Wiltshire; Dustin C. Smith; Stephen M. Fiore; Jeffrey S. Bedwell
- **Ano:** 2014
- **Periódico:** Frontiers in Psychology (ISSN 1664-1078)
- **Volume / artigo:** v. 5, art. 471
- **DOI:** [10.3389/fpsyg.2014.00471](https://doi.org/10.3389/fpsyg.2014.00471)
- **Link da página oficial:** <https://www.frontiersin.org/articles/10.3389/fpsyg.2014.00471/full> · **PDF (acesso aberto):** <https://www.frontiersin.org/articles/10.3389/fpsyg.2014.00471/pdf>

**Resumo.** Dois experimentos comparam um sistema de guitarra com realidade aumentada (Fretlight®) a um material instrucional padrão (diagramas), à luz de teorias de cognição musical corporificada. Todos os participantes melhoraram o desempenho ao longo do tempo, mas a condição Fretlight® produziu resultados significativamente melhores por efeitos de interação, incluindo melhor retenção de longo prazo após um intervalo de 2 semanas. **Relação com o InstaChord:** o fabricante promove o aprendizado de acordes e de teoria musical por graus [\[6\]][r6]; o artigo trata de aprendizagem de acordes com um instrumento que dá *feedback* imediato, sem avaliar o InstaChord em si. **Aplicação embarcada:** *feedback* visual embarcado (LEDs no braço) para guiar o aluno; **[Projeto]** a proposta SevenChord não tem display nem LED, então o retorno ao usuário é por sinais sonoros do buzzer.

### Verificação dos 8 artigos

| Ref. | Periódico | DOI | `type` no Crossref | Página oficial (HTTP real) |
|---|---|---|---|---|
| [\[A1\]][rA1] | IEEE Trans. Consumer Electronics, v. 43 n. 3 | `10.1109/30.628683` | `journal-article` | 200 (IEEE Xplore) |
| [\[A2\]][rA2] | IEEE Sensors Journal, v. 4 n. 5 | `10.1109/JSEN.2004.833152` | `journal-article` | 200 (IEEE Xplore) |
| [\[A3\]][rA3] | Sensors, v. 12 n. 9 | `10.3390/s120911734` | `journal-article` | 200 (MDPI) |
| [\[A4\]][rA4] | J. Audio Eng. Soc., v. 71 n. 12 | `10.17743/jaes.2022.0115` | `journal-article` | 200 (AES E-Library) |
| [\[B1\]][rB1] | Multimodal Technol. Interact., v. 3 n. 3 | `10.3390/mti3030057` | `journal-article` | 200 (MDPI) |
| [\[B2\]][rB2] | IEEE Access, v. 8 | `10.1109/ACCESS.2020.3019978` | `journal-article` | 200 (IEEE Xplore) |
| [\[B3\]][rB3] | Frontiers in Computer Science, v. 5 | `10.3389/fcomp.2023.1165442` | `journal-article` | 200 (Frontiers) |
| [\[B4\]][rB4] | Frontiers in Psychology, v. 5 | `10.3389/fpsyg.2014.00471` | `journal-article` | 200 (Frontiers) |

## 3.5 Comparativo com produtos similares

### 3.5.1 Produtos escolhidos

Foram comparados **cinco produtos comerciais reais** da mesma categoria (instrumentos eletrônicos portáteis de acompanhamento por acordes), de linhagens e épocas diferentes, todos com ficha oficial consultada em **2 nov. 2026**:

| Produto | Papel na comparação | Fonte oficial |
|---|---|---|
| **Suzuki Omnichord OM-108** | Linhagem clássica Omnichord: acompanhamento automático por acordes e placa de palhetada (*strumplate*) | [\[11\]][r11] · [\[12\]][r12] |
| **aiwa play RX01** (powered by InstaChord) | Versão de entrada com hardware “quase igual” ao do IC-31 e *software* simplificado | [\[9\]][r9] · [\[10\]][r10] |
| **LiberLive C1** | “Guitarra inteligente” sem cordas, dobrável, para iniciantes | [\[13\]][r13] |
| **HiChord** | Instrumento de bolso com botões de acorde e síntese em *software* | [\[16\]][r16] · [\[17\]][r17] |
| **Yamaha Sonogenic SHS-500** | Teclado portátil tipo *keytar*, com app de acordes (Chord Tracker) | [\[14\]][r14] · [\[15\]][r15] |

### 3.5.2 Tabela comparativa (critérios da seção 3.2)

“Não divulgado” = não consta na ficha oficial consultada (não significa que o recurso não exista). Valores de autonomia e preço são do fabricante.

| Critério (3.2) | **InstaChord+ IC-31** | Suzuki Omnichord OM-108 | aiwa play RX01 | LiberLive C1 | HiChord | Yamaha SHS-500 |
|---|---|---|---|---|---|---|
| **1. Processamento / síntese** | Sintetizador **SAM2695** (*wavetable* GM, 64/38 vozes) + MCU principal **não identificada** [\[4\]][r4] [\[1\]][r1] | Não divulgado (10 timbres, 4 oitavas) [\[11\]][r11] | Hardware “quase igual” ao do IC-31; chips não detalhados [\[9\]][r9] | Não divulgado [\[13\]][r13] | **STM32H750, Cortex-M7, 480 MHz**; síntese em *software* com 6 notas (12 osciladores), latência < 3 ms [\[17\]][r17] | 48 notas de polifonia, 30 timbres; processador não divulgado [\[14\]][r14] |
| **2. Memória** | Não identificada (MCU); *wavetable* interna ao SAM2695 [\[4\]][r4] | Não divulgado | Não divulgado | Não divulgado | Flash QSPI; SDRAM para o *looper* (~20 s × 6 trilhas) [\[17\]][r17] | Não divulgado |
| **3. Sistema operacional** | Não identificado [\[1\]][r1] [\[5\]][r5] | Não divulgado | Não divulgado | Não divulgado | Não divulgado [\[17\]][r17] | Não divulgado |
| **4. Sensores de execução e atuadores** | **6 pads** de borracha condutiva sensível à pressão (força vertical e lateral), botões, teclas direcionais, dial; alto-falante e OLED [\[8\]][r8] [\[6\]][r6] | 38 botões de acorde e placa de palhetada; alto-falante de 10 cm, 4,3 W [\[11\]][r11] [\[12\]][r12] | Mesma ergonomia de pads e botões, com menos modos (S, H, T, B) [\[9\]][r9] | Alto-falantes (agudo 5 W + grave 20 W); sensor de execução não divulgado [\[13\]][r13] | 7 botões de acorde, *joystick* de 8 direções, roda de volume, alto-falante, microfone (lotes 4+) [\[17\]][r17] | 37 teclas; alto-falante de 3,6 cm [\[14\]][r14] |
| **5. Comunicação com fio** | USB-C (carga, USB-MIDI) e P2 de 3,5 mm [\[1\]][r1] | Saída de linha mono, fone estéreo, **MIDI OUT (DIN)** e entrada DC [\[11\]][r11] | Cabo USB e adaptador AC (acessórios); **sem MIDI** [\[9\]][r9] | USB-C 5 V/3 A e saída de linha de 3,5 mm [\[13\]][r13] | USB-C (MIDI e áudio USB *class-compliant*), saída estéreo de 3,5 mm; saída MIDI TRS (lotes 4+) [\[17\]][r17] | USB para *host* (MIDI/áudio 44,1 kHz, 16 bits), fone e saída de linha [\[14\]][r14] |
| **6. Comunicação sem fio** | **BLE MIDI** (iOS e Mac) [\[1\]][r1] | Nenhuma listada [\[11\]][r11] | Sem Bluetooth [\[10\]][r10] | Não informado na ficha consultada [\[13\]][r13] | Não informado [\[16\]][r16] [\[17\]][r17] | **Bluetooth MIDI** [\[15\]][r15] (a ficha de especificações [\[14\]][r14] não lista) |
| **7. E/S (GPIO, ADC/DAC, PWM)** | Não identificados na MCU; DAC estéreo e entrada de microfone no SAM2695 [\[4\]][r4] | Não divulgado | Não divulgado | Não divulgado | Leitura dos botões por **ADC** (lotes 1–3) ou **I²C** (lotes 4+); áudio de 24 bits e 48 kHz [\[17\]][r17] | Áudio USB de 16 bits [\[14\]][r14] |
| **8. Energia e autonomia** | Li-ion **18650 de 3400 mAh, substituível**; ~10 h; carga ~8 h por USB-C [\[1\]][r1] [\[7\]][r7] | 8 pilhas AA ou adaptador AC; ~8 h; 3,7 W [\[11\]][r11] | Bateria de 3300 mAh [\[10\]][r10]; adaptador AC [\[9\]][r9] | 2 × Li-Po de 2000 mAh; 6 h (alto-falante) a ~12 h (externo) [\[13\]][r13] | Li-Po de 2400 mAh (lotes 4+), carregador TP4056, ~8–10 h, carga ~2 h; repouso automático em 30 s [\[17\]][r17] | 6 pilhas AA ou adaptador AC; autonomia não divulgada [\[14\]][r14] |
| **9. Firmware e atualização** | **Atualização por USB no navegador**; histórico público 1.1.0–2.0.7; OTA não identificada [\[5\]][r5] | Não divulgado | Ferramenta própria de atualização/restauração, citada em [\[5\]][r5] | Não divulgado | **Atualizador web** por USB-C, gratuito [\[16\]][r16] [\[17\]][r17] | Não divulgado |
| **10. Proteção e segurança** | Não identificada [\[1\]][r1] [\[2\]][r2] | Não divulgado | Não divulgado | Não divulgado | Não divulgado [\[17\]][r17] | Não divulgado |
| **11. Armazenamento externo** | Não identificado (apenas USB-C e 3,5 mm) [\[1\]][r1] | Não divulgado | Não divulgado | Não divulgado | Flash QSPI interna; nenhum outro armazenamento citado [\[17\]][r17] | Não divulgado |
| **12. UI / display** | **OLED**, teclas direcionais, 6 pads, botões, dial [\[2\]][r2] [\[8\]][r8] | Botões e controles de volume; sem display listado [\[11\]][r11] | Interface simplificada; sensibilidade global dos pads [\[9\]][r9] | Não divulgado [\[13\]][r13] | **OLED 64 × 32**, 7 botões, *joystick*, roda [\[17\]][r17] | LCD [\[14\]][r14] |
| **13. Documentação aberta** | Manual, histórico de versões e guia de desmontagem públicos; **arquivo STEP 3D da carcaça**; esquemas e código **não** públicos [\[1\]][r1] [\[5\]][r5] [\[8\]][r8] | Manual do proprietário (HTML/PDF) e *brochure* [\[11\]][r11] [\[12\]][r12] | Ficha e tabela comparativa [\[9\]][r9] [\[10\]][r10] | Ficha de especificações [\[13\]][r13] | **Manual técnico público** (MCU, carregador, lotes, motor de síntese) [\[17\]][r17] | Especificações públicas [\[14\]][r14] |
| **14. Preço de referência** | **¥ 42.900** (com impostos) [\[7\]][r7] | Não consta na página oficial [\[11\]][r11] | **¥ 32.780** na loja oficial [\[7\]][r7] (a tabela [\[9\]][r9] traz ¥ 29.800 e a página [\[10\]][r10], ¥ 37.800: valores de datas diferentes) | **US$ 359** (promocional; riscado US$ 449) [\[13\]][r13] | **US$ 320** [\[16\]][r16] | Não consta na ficha [\[14\]][r14] |

### 3.5.3 Leitura do comparativo **[Inferência]**

- **Documentação.** Só o IC-31 (chip de síntese) e o HiChord (MCU e carregador) têm componentes de processamento documentados; os demais não divulgam processador, memória ou SO. Na prática, a comparação técnica profunda só é possível entre IC-31 e HiChord, e mesmo assim a MCU do IC-31 permanece desconhecida.
- **Arquitetura de som.** O IC-31 entrega a polifonia a um **chip dedicado** (64 vozes), enquanto o HiChord faz **síntese em *software* em uma Cortex-M7 de 480 MHz com 6 notas** [\[17\]][r17]. Isso indica a troca entre polifonia/qualidade garantida por hardware dedicado e flexibilidade de sons por *software*; a proposta com ESP32 fica no extremo oposto, **sem síntese local**, e depende do *host* via BLE MIDI (reprodução parcial, ver 3.3.1).
- **Conectividade.** O IC-31 reúne USB-MIDI e BLE MIDI; o Omnichord usa **MIDI DIN**, o aiwa play não tem MIDI nem Bluetooth [\[9\]][r9] [\[10\]][r10] e, entre os comparados, o Bluetooth MIDI também aparece no SHS-500 [\[15\]][r15]. Isso mostra que o MIDI sem fio já é prática na categoria e justifica o BLE MIDI como saída da proposta.
- **Energia.** O IC-31 é o único da amostra com **célula 18650 padrão e substituível** [\[7\]][r7]; os demais usam pilhas AA (Omnichord, Yamaha) ou baterias Li-Po embutidas (C1, HiChord).
- **Preço.** Os valores estão em moedas (iene e dólar) e datas diferentes e **não foram convertidos**, então não há ranking de preço entre IC-31, C1 e HiChord. Dentro do mercado japonês, o aiwa play é a opção mais barata com a mesma base de hardware do IC-31.

## Referências

### Produto (InstaChord / aiwa play)

<a id="ref1"></a>[1] INSTACHORD. **Main specifications**. Disponível em: <https://instachord.com/overview/spec/>. Acesso em: 28 out. 2026.

<a id="ref2"></a>[2] INSTACHORD. **Instruction manual**. Disponível em: <https://instachord.com/overview/instruction/manual/>. Acesso em: 28 out. 2026.

<a id="ref3"></a>[3] INSTACHORD. **Hardware update application — IC-30 to IC-31 parts update**. Disponível em: <https://instachord.com/contact/upgrade/>. Acesso em: 28 out. 2026.

<a id="ref4"></a>[4] DREAM S.A.S. **SAM2695: Low power single chip synthesizer with effects and built-in codec**. Datasheet. Disponível em: <https://docs.dream.fr/pdf/Serie2000/SAM_Datasheets/SAM2695.pdf>. Acesso em: 28 out. 2026.

<a id="ref5"></a>[5] INSTACHORD. **Firmware update instructions and version history**. Disponível em: <https://instachord.com/overview/howto_update/>. Acesso em: 28 out. 2026.

<a id="ref6"></a>[6] INSTACHORD. **Product overview**. Disponível em: <https://instachord.com/overview/>. Acesso em: 28 out. 2026.

<a id="ref7"></a>[7] INSTACHORD OFFICIAL STORE. **InstaChord+ IC-31 product information and FAQ**. Disponível em: <https://shop.instachord.com/pages/lp01>. Acesso em: 28 out. 2026.

<a id="ref8"></a>[8] INSTACHORD. **Hardware update method (disassembly guide, IC-30)**. Disponível em: <https://instachord.com/hw_update/>. Acesso em: 29 out. 2026.

<a id="ref9"></a>[9] INSTACHORD. **aiwa play / InstaChord comparison table**. Disponível em: <https://instachord.com/overview/aiwaplay-instachord/>. Acesso em: 29 out. 2026.

<a id="ref10"></a>[10] AIWA DIGITAL. **aiwa play RX01 (official site)**. Disponível em: <https://aiwa-digital.com/rx01_detail/>. Acesso em: 29 out. 2026.

### Produtos similares

<a id="ref11"></a>[11] SUZUKI MUSICAL INSTRUMENT MFG. **Omnichord OM-108 — Specifications**. Disponível em: <https://suzukimusic-global.com/products_single.php?products_cd=321>. Acesso em: 30 out. 2026.

<a id="ref12"></a>[12] SUZUKI MUSICAL INSTRUMENT MFG. **Omnichord OM-108 (brochure)**. Disponível em: <https://www.suzuki-music.co.jp/app/uploads/OM-108_catalogEN2312.pdf>. Acesso em: 30 out. 2026.

<a id="ref13"></a>[13] LIBERLIVE. **LiberLive C1 — Stringless Smart Instrument for Beginners**. Disponível em: <https://liberlive.com/pages/liberlive-c1>. Acesso em: 30 out. 2026.

<a id="ref14"></a>[14] YAMAHA CORPORATION OF AMERICA. **SHS-500 — Specs (Sonogenic)**. Disponível em: <https://usa.yamaha.com/products/musical_instruments/entertainment/shs/shs-500/specs.html>. Acesso em: 30 out. 2026.

<a id="ref15"></a>[15] YAMAHA CANADA MUSIC. **SHS-500 — Overview (Portable Keyboards)**. Disponível em: <https://ca.yamaha.com/en/musical-instruments/keyboards/products/portable-keyboards/shs-500/>. Acesso em: 30 out. 2026.

<a id="ref16"></a>[16] HICHORD. **HiChord — pocket instrument (official store)**. Disponível em: <https://hichord.shop/>. Acesso em: 30 out. 2026.

<a id="ref17"></a>[17] HICHORD. **HiChord Manual (technical specs, batches, battery)**. Disponível em: <https://updater.hichord.shop/manual/>. Acesso em: 30 out. 2026.

### ESP32, ESP-IDF e BLE MIDI

<a id="ref18"></a>[18] ESPRESSIF SYSTEMS. **ESP32 Series Datasheet**. Disponível em: <https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf>. Acesso em: 31 out. 2026.

<a id="ref19"></a>[19] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — Analog to Digital Converter (ADC) Oneshot Mode Driver (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/adc/adc_oneshot.html>. Acesso em: 31 out. 2026.

<a id="ref20"></a>[20] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — Inter-Integrated Circuit (I2C) (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/i2c.html>. Acesso em: 31 out. 2026.

<a id="ref21"></a>[21] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — NimBLE-based Host APIs (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/bluetooth/nimble/index.html>. Acesso em: 31 out. 2026.

<a id="ref22"></a>[22] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — Fatal Errors (Brownout)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/fatal-errors.html>. Acesso em: 31 out. 2026.

<a id="ref23"></a>[23] ESPRESSIF SYSTEMS. **espressif/ble_midi — BLE profile for MIDI over BLE (BLE-MIDI)**. ESP Component Registry (versão consultada: 0.1.0~2). Disponível em: <https://components.espressif.com/components/espressif/ble_midi>. Acesso em: 31 out. 2026.

<a id="ref24"></a>[24] SPARKFUN ELECTRONICS. **MIDI BLE Tutorial — Create a Basic BLE Peripheral** (UUIDs do serviço e da característica BLE-MIDI). Disponível em: <https://learn.sparkfun.com/tutorials/midi-ble-tutorial/create-a-basic-ble-peripheral>. Acesso em: 31 out. 2026.

<a id="ref25"></a>[25] ESPRESSIF SYSTEMS. **ESP-USB — USB Device Stack (ESP32-S3), TinyUSB e classe MIDI**. Disponível em: <https://docs.espressif.com/projects/esp-usb/en/latest/esp32s3/usb_device.html>. Acesso em: 31 out. 2026.

<a id="ref26"></a>[26] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — GPIO & RTC GPIO (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/gpio.html>. Acesso em: 31 out. 2026.

<a id="ref27"></a>[27] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — LED Control (LEDC) (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/ledc.html>. Acesso em: 31 out. 2026.

<a id="ref28"></a>[28] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — FreeRTOS (IDF) (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/freertos_idf.html>. Acesso em: 31 out. 2026.

<a id="ref29"></a>[29] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — Sleep Modes (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/sleep_modes.html>. Acesso em: 31 out. 2026.

<a id="ref30"></a>[30] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — Watchdogs (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/wdts.html>. Acesso em: 31 out. 2026.

<a id="ref31"></a>[31] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — Secure Boot v2 (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/secure-boot-v2.html>. Acesso em: 31 out. 2026.

<a id="ref32"></a>[32] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — Flash Encryption (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/flash-encryption.html>. Acesso em: 31 out. 2026.

<a id="ref33"></a>[33] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — Non-Volatile Storage (NVS) Library (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/storage/nvs_flash.html>. Acesso em: 31 out. 2026.

<a id="ref34"></a>[34] ESPRESSIF SYSTEMS. **ESP-IDF Programming Guide — Over The Air Updates (OTA) (ESP32)**. Disponível em: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/ota.html>. Acesso em: 31 out. 2026.

### Bases consultadas sem resultado para o InstaChord (seção 3.2.1)

<a id="refC1"></a>[C1] FEDERAL COMMUNICATIONS COMMISSION. **Equipment Authorization System (EAS) — busca de concessões por requerente/FCC ID**. Disponível em: <https://apps.fcc.gov/oetcf/eas/>. Acesso em: 2 nov. 2026. (Consulta por provedor de dados que lê a base da FCC; ver 3.2.2.)

<a id="refC2"></a>[C2] MINISTÉRIO DOS ASSUNTOS INTERNOS E COMUNICAÇÕES DO JAPÃO (MIC). **Search for equipment with technical standards conformity certification (Giteki)**. Disponível em: <https://www.tele.soumu.go.jp/giteki/SearchServlet?pageID=js01>. Acesso em: 2 nov. 2026. (Página indicada pela busca web; formulário interativo **não** foi consultado — ver 3.2.1.)

<a id="refC3"></a>[C3] INSTACHORD (Yuichi). **InstaChord disassembly, pad sensitivity adjustment and button replacement** (vídeo oficial de desmontagem do IC-30). Disponível em: <https://www.youtube.com/watch?v=-01nfS2Wabs>. Acesso em: 2 nov. 2026. (Localizado pela busca; vídeo **não** analisado quadro a quadro — ver 3.2.1.)

### Artigos de periódico (seção 3.4)

<a id="refA1"></a>[A1] HYUN, Min-Ho; NA, Jong-Hyun; HWANG, Sun-Young. Design of a pipelined music synthesizer based on the wavetable method. **IEEE Transactions on Consumer Electronics**, v. 43, n. 3, p. 605–613, 1997. DOI: [10.1109/30.628683](https://doi.org/10.1109/30.628683). Disponível em: <https://ieeexplore.ieee.org/document/628683>. Acesso em: 1 nov. 2026.

<a id="refA2"></a>[A2] SHIMOJO, M.; NAMIKI, A.; ISHIKAWA, M.; MAKINO, R.; MABUCHI, K. A tactile sensor sheet using pressure conductive rubber with electrical-wires stitched method. **IEEE Sensors Journal**, v. 4, n. 5, p. 589–596, 2004. DOI: [10.1109/JSEN.2004.833152](https://doi.org/10.1109/JSEN.2004.833152). Disponível em: <https://ieeexplore.ieee.org/document/1331366>. Acesso em: 1 nov. 2026.

<a id="refA3"></a>[A3] GOMEZ, Carles; OLLER, Joaquim; PARADELLS, Josep. Overview and evaluation of Bluetooth Low Energy: an emerging low-power wireless technology. **Sensors**, v. 12, n. 9, p. 11734–11753, 2012. DOI: [10.3390/s120911734](https://doi.org/10.3390/s120911734). Disponível em: <https://www.mdpi.com/1424-8220/12/9/11734>. Acesso em: 1 nov. 2026.

<a id="refA4"></a>[A4] SEVERI, Leonardo; CUCCARESE, Antonio; BIANCO, Andrea; ROTTONDI, Cristina. Assessment of recovery journal-based packet loss concealment techniques for low-latency MIDI streaming. **Journal of the Audio Engineering Society**, v. 71, n. 12, 2023. DOI: [10.17743/jaes.2022.0115](https://doi.org/10.17743/jaes.2022.0115). Disponível em: <https://www.aes.org/e-lib/browse.cfm?elib=22349>. Acesso em: 1 nov. 2026.

<a id="refB1"></a>[B1] FRID, Emma. Accessible digital musical instruments—a review of musical interfaces in inclusive music practice. **Multimodal Technologies and Interaction**, v. 3, n. 3, art. 57, 2019. DOI: [10.3390/mti3030057](https://doi.org/10.3390/mti3030057). Disponível em: <https://www.mdpi.com/2414-4088/3/3/57>. Acesso em: 1 nov. 2026.

<a id="refB2"></a>[B2] DAVANZO, Nicola; AVANZINI, Federico. Hands-free accessible digital musical instruments: conceptual framework, challenges, and perspectives. **IEEE Access**, v. 8, p. 163975–163995, 2020. DOI: [10.1109/ACCESS.2020.3019978](https://doi.org/10.1109/ACCESS.2020.3019978). Disponível em: <https://ieeexplore.ieee.org/document/9179732>. Acesso em: 1 nov. 2026.

<a id="refB3"></a>[B3] LINDETORP, Hans; SVAHN, Maria; HÖLLING, Josefine; FALKENBERG, Kjetil; FRID, Emma. Collaborative music-making: special educational needs school assistants as facilitators in performances with accessible digital musical instruments. **Frontiers in Computer Science**, v. 5, art. 1165442, 2023. DOI: [10.3389/fcomp.2023.1165442](https://doi.org/10.3389/fcomp.2023.1165442). Disponível em: <https://www.frontiersin.org/articles/10.3389/fcomp.2023.1165442/full>. Acesso em: 1 nov. 2026.

<a id="refB4"></a>[B4] KEEBLER, Joseph R.; WILTSHIRE, Travis J.; SMITH, Dustin C.; FIORE, Stephen M.; BEDWELL, Jeffrey S. Shifting the paradigm of music instruction: implications of embodiment stemming from an augmented reality guitar learning system. **Frontiers in Psychology**, v. 5, art. 471, 2014. DOI: [10.3389/fpsyg.2014.00471](https://doi.org/10.3389/fpsyg.2014.00471). Disponível em: <https://www.frontiersin.org/articles/10.3389/fpsyg.2014.00471/full>. Acesso em: 1 nov. 2026.

<!-- Definições de links (uma por referência) -->

[r1]: https://instachord.com/overview/spec/
[r2]: https://instachord.com/overview/instruction/manual/
[r3]: https://instachord.com/contact/upgrade/
[r4]: https://docs.dream.fr/pdf/Serie2000/SAM_Datasheets/SAM2695.pdf
[r5]: https://instachord.com/overview/howto_update/
[r6]: https://instachord.com/overview/
[r7]: https://shop.instachord.com/pages/lp01
[r8]: https://instachord.com/hw_update/
[r9]: https://instachord.com/overview/aiwaplay-instachord/
[r10]: https://aiwa-digital.com/rx01_detail/
[r11]: https://suzukimusic-global.com/products_single.php?products_cd=321
[r12]: https://www.suzuki-music.co.jp/app/uploads/OM-108_catalogEN2312.pdf
[r13]: https://liberlive.com/pages/liberlive-c1
[r14]: https://usa.yamaha.com/products/musical_instruments/entertainment/shs/shs-500/specs.html
[r15]: https://ca.yamaha.com/en/musical-instruments/keyboards/products/portable-keyboards/shs-500/
[r16]: https://hichord.shop/
[r17]: https://updater.hichord.shop/manual/
[r18]: https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf
[r19]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/adc/adc_oneshot.html
[r20]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/i2c.html
[r21]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/bluetooth/nimble/index.html
[r22]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/fatal-errors.html
[r23]: https://components.espressif.com/components/espressif/ble_midi
[r24]: https://learn.sparkfun.com/tutorials/midi-ble-tutorial/create-a-basic-ble-peripheral
[r25]: https://docs.espressif.com/projects/esp-usb/en/latest/esp32s3/usb_device.html
[r26]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/gpio.html
[r27]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/ledc.html
[r28]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/freertos_idf.html
[r29]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/sleep_modes.html
[r30]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/wdts.html
[r31]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/secure-boot-v2.html
[r32]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/flash-encryption.html
[r33]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/storage/nvs_flash.html
[r34]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/ota.html
[rB1]: https://www.mdpi.com/2414-4088/3/3/57
[rB2]: https://ieeexplore.ieee.org/document/9179732
[rB3]: https://www.frontiersin.org/articles/10.3389/fcomp.2023.1165442/full
[rB4]: https://www.frontiersin.org/articles/10.3389/fpsyg.2014.00471/full
[rC1]: https://apps.fcc.gov/oetcf/eas/
[rC2]: https://www.tele.soumu.go.jp/giteki/SearchServlet?pageID=js01
[rC3]: https://www.youtube.com/watch?v=-01nfS2Wabs
[rA1]: https://ieeexplore.ieee.org/document/628683
[rA2]: https://ieeexplore.ieee.org/document/1331366
[rA3]: https://www.mdpi.com/1424-8220/12/9/11734
[rA4]: https://www.aes.org/e-lib/browse.cfm?elib=22349

## Verificação de links

Todos os links citados foram abertos em **2 nov. 2026**. Os sites da IEEE, MDPI, AES, FCC e MIC bloqueiam clientes automatizados (HTTP 202/403 ao `curl`); essas páginas foram abertas por *fetch* real, com resposta 200 e conferência de título, periódico e DOI. Os links `doi.org` redirecionam para essas páginas.
