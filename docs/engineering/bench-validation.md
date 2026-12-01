# Validação de bancada

## Timbre de piano no buzzer passivo · 01/12/2026

O firmware gravado na COM3 iniciou com três vozes a 48.000 amostras/s no D33 e anunciou SevenChord. No acorde de partida, a leitura do pino retornou 15 níveis altos e 113 baixos. A ESP32 gerou 64 blocos de 96 amostras em média de 334 µs por bloco, com máximo de 611 µs. Todos ficaram dentro do prazo de 2.000 µs. A medição cobre o acorde de partida.

No teste de host, uma nota de 750 Hz a volume 127 produziu amplitude fundamental de 24,83 passos PWM no ataque e 16,70 após cerca de meio segundo. A amplitude do segundo harmônico caiu de 3,47 para 0,01 passo nas mesmas janelas. A análise da tríade detectou Dó5, Mi5 e Sol5 simultaneamente. Esses valores descrevem o sinal digital. A avaliação de ouvido deste novo timbre ainda depende da escuta do grupo. Resposta em frequência e distorção acústica do buzzer: Não medido (instrumento/componente ausente na bancada).

## Queda e retomada na montagem final com Android · 01/12/2026

Uma única execução com o perfil combinado apresentou a sequência abaixo. Os tempos são milissegundos desde o boot. Os quadros de alturas vêm do motor que alimenta o falante. [Captura serial selecionada](evidencias/android-reconexao.txt).

| Etapa | Resultado observado na ESP32 |
| --- | --- |
| Primeira assinatura | Conexão em 32.163 ms, notificações habilitadas em 37.180 ms. A tecla Dó produziu 72, 76 e 79 no áudio local. |
| Interrupção | Notificações desabilitadas em 78.033 ms e desconexão em 78.036 ms. Durante a queda, Ré produziu 74, 78 e 81. |
| Retomada | Nova conexão em 90.465 ms, notificações habilitadas em 96.119 ms e Mi produziu 76, 80 e 83. A soltura limpou as vozes. |

O log comprova a troca de estado do enlace e o processamento musical local. O usuário concluiu o roteiro e relatou que não ouviu o falante. A escuta de Ré durante a queda ficou sem comprovação acústica. O grupo escolheu voltar ao buzzer passivo. Para comprovar também o lado receptor, anexar o vídeo ou o log do nRF Connect com notificações antes e depois da reconexão.

## Escuta do falante e perfil de apresentação

O usuário ouviu o falante na versão de uso diário e confirmou que continua mais baixo que o buzzer. O nível inicial e o teto digital são 127. A placa sintetiza as três vozes em conjunto. O RMS da nota já alcançou 28,687 passos em uma escala PWM de 0 a 64, cujo limite teórico para o RMS sem componente contínua é 32. Mesmo com uma forma de onda extrema, o ganho digital restante para essa nota seria de aproximadamente 0,95 dB. Esse cálculo não prevê a resposta acústica do transdutor.

Na montagem prevista, o resistor de 470 Ω limita a corrente de um falante nominal de 8 Ω ligado ao D33. Aumentar a potência acústica de forma substancial requer um estágio amplificador apropriado para 8 Ω e 0,5 W, com limite de ganho. Mantenha o resistor na montagem atual.

O perfil combinado iniciou pela COM3, gerou o acorde de partida (64 blocos, média 240 µs, máximo 502 µs) e anunciou SevenChord. O PC detectou o anúncio nas duas tentativas. As janelas de conexão encerraram sem registro de notificações no PC. Em seguida foi regravado o perfil de uso diário e confirmado o boot. O ensaio posterior com Android está registrado acima.

## Volume e jingles na ESP32

A placa foi gravada na COM3 com o perfil de alto-falante no D33. O ensaio físico aplica comandos na fila do motor, mede as amostras aceitas pelo driver I2S e registra as alturas no visor. Cada medição usa 48.000 amostras e remove a média do PWM. [Procedimento](../../tests/board/audio/README.md) · [captura serial](evidencias/audio-esp32.txt).

| Som | Volume 63 após oito apertos em − | Volume 127 | Alturas observadas |
| --- | ---: | ---: | --- |
| Nota | 14,234 | 28,687 | Dó5 |
| Acorde | 10,050 | 20,254 | Dó5, Mi5 e Sol5 no mesmo quadro |

O RMS digital caiu para cerca de 49,6% nas duas comparações. *Bate o Sino* e *Noite Feliz* percorreram as sequências de alturas esperadas. As respectivas janelas de um segundo apresentaram RMS de 28,626 e 28,685 passos PWM. Ao terminar o segundo jingle, o visor registrou todas as vozes inativas e o RMS foi zero. O teste exercitou o caminho musical a partir de eventos injetados. A escuta subjetiva e a comparação de pressão sonora com o buzzer dependem de uma verificação acústica. Nível acústico em dB SPL: Não medido (instrumento/componente ausente na bancada).

| Partida de uso normal | Blocos de 96 amostras | Média (µs) | Máximo (µs) | Blocos ≥ 2.000 µs |
| --- | ---: | ---: | ---: | ---: |
| 1 | 64 | 230 | 306 | 0 |
| 2 | 64 | 229 | 306 | 0 |
| 3 | 64 | 229 | 306 | 0 |

## Alto-falante autônomo e visor (2026-12-01)

O usuário ouviu som baixo no primeiro teste com resistor em série e relatou melhora ao aumentar o ciclo de trabalho. Depois aprovou o visor, mas relatou notas inaudíveis com o perfil de arpejo. O firmware daquele perfil alternava uma frequência por vez e o acorde incluía três notas repetidas uma oitava acima. A causa acústica do silêncio naquela montagem ficou indeterminada.

| Verificação na nova versão | Resultado observado |
| --- | --- |
| Gravação e boot | ESP32 na COM3, escrita verificada. Com o servidor do visor parado, o firmware iniciou o áudio de três vozes a 32 kHz no GPIO33 e chegou a `instrument ready`. A placa estava alimentada pelo USB do notebook. |
| Saída elétrica de partida | Durante a tríade de Dó4, Mi4 e Sol4, a leitura digital do próprio D33 retornou 57 níveis altos e 71 baixos em 128 amostras. Isso comprova comutação no pino. A leitura não mede tensão na bobina, pressão sonora ou as frequências acústicas. |
| Entrada real e visualização | A COM3 enviou as sete teclas naturais individualmente no modo Nota seca. No modo Acorde, um único quadro de Dó maior trouxe 60, 64 e 67 simultaneamente, com os outros três campos de compatibilidade inativos. O navegador indicou conexão com o instrumento. |
| Síntese e regressão em software | O teste de espectro encontrou as três frequências na mesma janela de áudio para Dó maior e Dó menor. Nove suítes C, 64 testes Python e a simulação passaram. O QEMU encerrou com zero notas ativas. |
| Escuta da nova tríade pelo falante | O usuário relatou volume baixo e distorção ocasional antes do ajuste seguinte. Nível acústico, distorção e resposta em frequência: Não medido (instrumento/componente ausente na bancada). |

**Ajuste de volume e suavização.** Os perfis autônomos passam a iniciar em 127. Em um teste numérico de uma voz a 750 Hz no máximo, a razão RMS entre os harmônicos 2 a 8 e a fundamental foi de 4,51% no sinal PWM decodificado, incluindo o terceiro harmônico intencional. Os testes também cobrem a tríade simultânea, a rampa, o silêncio após a soltura e a redução do ganho. A equalização acústica do falante e do buzzer, a distorção acústica e o ganho em dB SPL dependem de medição com cada transdutor.

Na placa física, a gravação do perfil do falante foi verificada e o boot informou três vozes a 48 kHz no GPIO33. Durante a tríade de partida, o pino retornou 52 leituras altas e 76 baixas em 128 amostras. O visor local recebeu quadros reais após a atualização. O caminho de USB direto da versão estática foi exercitado com quadros de teste fragmentados, conexão, desconexão e cifras. A escuta comparativa do novo perfil do falante e do buzzer segue pendente.

**Revisão de volume do falante (2026-12-01).** No volume 127, com as mesmas frequências e uma janela de um segundo, o reforço aumentou o nível RMS da componente alternada do PWM em 2,66 dB para Dó4 maior e 2,13 dB para Dó5 maior. A segunda tríade corresponde ao registro gravado na placa. A gravação na COM3 teve o hash verificado, o firmware chegou a `instrument ready` a 48 kHz e o D33 retornou 66 níveis altos e 62 baixos no teste de partida. Ganho acústico em dB SPL: Não medido (instrumento/componente ausente na bancada). A publicação do visor foi verificada por HTTPS. A seleção da porta USB no domínio público depende de autorização no navegador do usuário.

**Segunda comparação do falante.** O usuário relatou que o falante seguia baixo. O novo timbre mantém o registro Dó5 e muda a distribuição de energia dentro de cada ciclo também no modo Nota. Com o mesmo estímulo, os valores RMS do perfil anterior e do atual foram 23,723 e 28,690 passos PWM para a nota (+1,65 dB), e 17,516 e 20,272 para a tríade (+1,27 dB). As três alturas passaram no teste de espectro. Os números são relativos ao firmware anterior no domínio digital. A escuta comparativa com o buzzer e a medida de pressão sonora no falante continuam pendentes. O [relatório do trabalho](trabalho-final.md) descreve o protocolo de ensaio físico e as demais evidências.

Para repetir, ligue a placa, escute a tríade curta de partida, segure e solte Dó no modo Acorde e mude a direção para baixo para comparar maior e menor. O visor é opcional. As sessões anteriores e o roteiro de medições seguem abaixo.

**Ordem de uso na primeira sessão com a placa completa:** seção 0, depois 1, 2, 3, 4, 5 e 8; as
seções 6, 7 e 9 consolidam critérios, ajustam valores e tratam os opcionais.

Ferramentas: `.\scripts\dev.ps1` (ver `DEVELOPMENT.md`), nRF Connect (ou outro
monitor BLE/MIDI), um celular ou PC com sintetizador BLE-MIDI, e, para a
latência, um analisador lógico ou osciloscópio.

## Resultados da sessão de bancada (2026-11-26)
Placa: ESP32 DevKit V1, ESP32-D0WD-V3 rev v3.1, Flash de 4 MB, porta COM3. Montagem: **só a ESP32
nua** (sem teclas, volume, joystick, buzzer, sensor de impacto nem MPU-6050). Host: celular
Android com nRF Connect. Alimentação: USB do notebook. Nada abaixo foi estimado: o que não foi
medido está marcado.

Como a placa estava nua, usei o **modo de bancada** (`profiles/sdkconfig.bench`, `dev.ps1 bench-build` e
`bench-flash`): um roteiro em loop injeta teclas, palhetadas, troca de modo e volume nas filas
reais, e o motor, a fila, o `midi_tx` e o BLE MIDI reais enviam para o celular. Nesse modo os
drivers de teclas, joystick e hit **não são iniciados**.

### Resumo
| Item | Resultado |
|---|---|
| Boot, anúncio e identificação do chip | OK: `power-on`, `instrument ready`, `advertising as SevenChord` |
| Enlace BLE MIDI com o celular (CC 123, Program Change 0, CC 7 = 100 ao habilitar as notificações) | OK, conferido no nRF Connect (`B7 90 B0 7B 00 90 C0 00 90 B0 07 64`) |
| Roteiro de bancada pelo BLE real (notas, volume, lotes de Note Off num só pacote) | OK nos prints (`9C D3 B0 07 6C` = CC 7 108; `83 CA 80 43 00 …` = 4 Note Off em um pacote; `91 BE 80 57 00`) |
| Fila de transmissão sob o roteiro | `overflow=0`, `dropped=0`, `send_errors=0` em todos os trechos medidos |
| **Teste de 30 min contínuos** | **NÃO atingido** (ver abaixo): resets por brown-out |
| Notas presas | **Não medido no host** (sem sintetizador); no firmware, fila e motor sem perda |
| Ligações elétricas, ADC, calibração do joystick, buzzer, hit | **Não medido (componente ausente na bancada)** |
| Latência externa (GPIO 32) | **Não medido (sem analisador lógico nem osciloscópio)** |
| Som em app sintetizador, PC/iOS/macOS | **Não medido** (ver "PC" abaixo) |

### Defeitos achados e corrigidos nesta sessão
1. **Buzzer: notas acima de ~976 Hz falhavam.** O LEDC escolhia sozinho o relógio de 1 MHz, que limita um timer de 10 bits a ~976 Hz: 208 erros `requested frequency 988…1760 and duty resolution 10 can not be achieved` em ~150 s, incluindo o tom de "conectado" (1760 Hz). Corrigido fixando o relógio APB (80 MHz). Depois da correção, **0 erros do LEDC** em ~35 min. O som em si não foi ouvido (sem buzzer).
2. **Latência interna: um máximo de 3,8 s era artefato.** Uma marca de um evento cujas mensagens foram canceladas inflava a amostra seguinte. Corrigido; o máximo caiu para dezenas de milissegundos.

### Latência **interna** (da entrada na fila até o retorno de `esp_ble_midi_send_multi`)
Não inclui ISR, debounce nem o intervalo de conexão BLE (a notificação ainda espera o próximo evento de conexão). **Não é a latência externa** pedida pelo critério de 30 ms; essa continua não medida.

| Trecho | Amostras | Mín. | Média | Máx. |
|---|---|---|---|---|
| Rodada 1, último boot (1301,9 s de uptime) | 3317 | 1,148 ms | 2,954 ms | 41,015 ms |
| Rodada 2, primeiro boot (460,5 s) | 1479 | 1,298 ms | 3,025 ms | 32,576 ms |

Os máximos incluem as rajadas de estresse do roteiro (a cada 5 ciclos).

### Pilha livre mínima por tarefa (sob o roteiro, BLE conectado)
| Tarefa | Tamanho | Livre mínima medida |
|---|---|---|
| `midi_tx` | 4096 B | 1436 B |
| `chord_engine` | 4096 B | 1960 B |
| `feedback` | 3072 B | 2404 B (1012 B visto uma vez durante os erros do LEDC, antes da correção) |
| `bench` | 4096 B | 2048 B |
| `strum`, `scan_buttons`, `hit` | — | **Não medido** (tarefas não iniciadas no modo de bancada) |

Os tamanhos não foram alterados.

### Estabilidade
Duas rodadas com o celular conectado, notificações ligadas e o roteiro em loop. **Nenhuma cumpriu 30 min contínuos.**

| Rodada | Configuração | Duração capturada | Resets por brown-out | Tempo com link MIDI ativo |
|---|---|---|---|---|
| 1 | cabo e porta USB do notebook, potência BLE padrão | 2100 s | **2** (em 286,7 s e 510,6 s de uptime) | 228,3 s + 350,4 s + 907,7 s = **1486,4 s (24,8 min)**; maior trecho contínuo **907,7 s (15,1 min)**; 169 ciclos concluídos, nenhum cortado |
| 2 | outro cabo e outra porta, potência BLE −6 dBm | capturada até eu parar (a pedido) | **6** em 7 boots | 409,8 s no primeiro boot (46 ciclos concluídos); depois nenhuma reconexão registrada no log |

Em cada reset, o log registra `E BOD: Brownout detector was triggered` e o motivo
`BROWN-OUT (supply dropped)`. Na rodada 2, houve **4 brown-outs seguidos logo no início do boot**
(durante a inicialização do controlador Bluetooth, ~0,5 s) e outro com **nenhum host conectado**
(aos 720,6 s), então **não depende só do tráfego BLE de notificações**. Também apareceram, antes
de um dos boots, ~1100 linhas de lixo na serial e ~29 banners seguidos do ROM, compatíveis com
reinicializações rápidas.

Leitura honesta: o problema observado é de **alimentação** (a tensão cai abaixo do limiar do
detector com a placa nesta fonte USB). O tratamento tentado nesta sessão, **trocar cabo/porta e
reduzir a potência do BLE para −6 dBm, não eliminou** os brown-outs, e as duas mudanças foram
feitas juntas, então não dá para dizer qual ajudou ou se algo ajudou. O detector de brown-out
**continua ligado** (não foi desabilitado nem houve gravação de eFuse). O firmware não é a causa
comprovada, mas também não foi provado que não contribui. Próximas tentativas para o grupo:
carregador de parede ou power bank no lugar da porta do notebook, hub USB alimentado, cabo curto
de qualidade, capacitor de 100 a 470 µF entre 3V3 e GND perto do módulo, e repetir a rodada de
30 min.

A opção `SEVENCHORD_BLE_TX_POWER` (padrão: controlador) ficou no código como recurso, sem efeito
comprovado.

### PC (Windows)
Instalei o MIDIberry e as ferramentas `tools/win_midi_monitor.py` e `tools/ble_midi_monitor.py`
(venv fora do repositório, `bleak` 3.1.0). **O teste pelo PC não foi concluído:** o Windows tinha
um pareamento antigo do SevenChord, passou a não enxergar a placa no scan e o monitor travou ao abrir
a porta MIDI (a ferramenta ganhou timeout). A causa não foi confirmada. As duas ferramentas ficaram
no repositório como código, validadas apenas pelo decodificador (pacotes reais do celular), não em
uso real contra a placa.

## Resultados com os componentes montados (2026-11-26, segunda sessão)
Montagem em protoboard: 7 teclas de acorde, "−" e "+" de volume, botão e eixos do joystick, buzzer passivo e a ESP32. Perfil `profiles/sdkconfig.hw` (`dev.ps1 hw-build` e `hw-flash`): drivers reais com o log de entrada. Medições por captura serial com limite de tempo e por um programa temporário de leitura crua dos GPIOs (fora do repositório).

| Item | Resultado |
|---|---|
| 7 teclas de acorde (GPIO 13, 14, 4, 16, 17, 18, 19) | OK: cada aperto e soltura registrado, na ordem certa |
| Botão do joystick (GPIO 25) | OK |
| Joystick, eixos X (GPIO 34) e Y (GPIO 35) | OK: cada eixo vai de 0 a 4095; repouso medido em X ≈ 1870 e Y ≈ 1835, sem erros de ADC |
| "−" (GPIO 23) e "+" (GPIO 27) | **NÃO FUNCIONAM**: nenhum evento em capturas completas de 60 s e 90 s. Os pinos funcionam (responderam a um fio ligado ao GND); o defeito está na ligação dos dois botões (lado GND) |
| Buzzer (som) | **Não medido**: não houve confirmação auditiva nesta sessão |
| Latência externa, ruído do ADC em número, teste de 30 min | **Não medido** |
| BLE MIDI com o celular (nRF Connect) | OK, confirmado pelo usuário com este firmware |
| BLE MIDI com o PC (Windows) | **NÃO FUNCIONOU**: o Windows lista a placa, mas a conexão não se completa (o log da placa não registra tentativa de conexão); o monitor travou ao abrir a porta MIDI; o cliente BLE direto teve timeout. Adaptador: MediaTek MT7921. O celular funciona com a mesma placa, o que aponta para o lado do PC (hipótese, não comprovada) |

### Som (terceira sessão, só por software)
- Adicionados: toque de boot, buzzer uma oitava acima e espelho serial `~M` com `dev.ps1 pc-synth`. Verificados: testes de host (6/6, incluindo o da oitava), build sem avisos, QEMU PASS, boot limpo na placa, `pc-synth-test` abre o sintetizador do Windows e envia o acorde sem erro, `pc-synth` abre a COM3 sem reiniciar a placa.
- **Não verificado:** ninguém ouviu o buzzer nem o sintetizador do PC; nenhuma linha `~M` real foi decodificada em hardware (precisa de palhetada); a folga de pilha da `midi_tx` com o espelho ligado **não foi medida** (tarefa só mede sob atividade). Tudo isso está no checklist.

### Modos, direção do joystick, volume e som no PC (2026-11-27)
- **Calibração dos eixos (log do firmware de teste):** repouso X ≈ 1870 e Y ≈ 1835; empurrando até o fim, X vai a ~0 (esquerda) e ~4095 (direita), Y a ~0 (cima) e ~4095 (baixo). As direções saíram como esperado (`dir=` 3 e 4 em X, 1 e 2 em Y). A ordem física que o usuário empurrou não foi confirmada por ele; a conferência dos lados foi pedida de ouvido.
- **Relato do usuário (avaliação de ouvido, sem medidas):** o buzzer "muito bom" (bipes de modo e de volume); os modos de direção (acorde normal, menor, bemol, sustenido), o clique curto (acorde ↔ nota seca) e o volume "funcionando muito bem" no som do PC pelo cabo. O usuário depois testou a **palhetada** e a conferência de **sustenido/bemol** de ouvido e relatou que estão "funcionando perfeitamente, da forma correta" (2026-11-27; avaliação de ouvido, sem medidas).
- **Verificado por software:** testes de host 8/8 (incluindo a tempestade aleatória com direções e cliques), build com 0 avisos nos perfis padrão, hardware, bancada e só-cabo, e QEMU PASS com os novos modos (variações menor, bemol e sustenido conferidas nas notas da simulação).
- **Não medido, dispensado pelo grupo em 2026-11-27:** latência da direção ao som, folga de pilha das tarefas com os novos eventos e o tempo ideal do clique longo (700 ms é um valor inicial). Continuam como "Não medido"; ver `next-steps.md`.

### Celular com MIDI BLE Connect (2026-11-27)
Com o MIDI BLE Connect conectado ao SevenChord, o log da placa mostrou notificações BLE saindo e, espelhadas em `~M`: CC 7 = 6C, 74, 7C, 7F (volume 108, 116, 124 e 127 pelo "+", o que confirma o caminho do botão de volume até a mensagem MIDI) e Note On `90 4F 7F`, `90 4C 7F`, `90 48 7F`. **Não saiu som no celular** com o app "Fluid..." que o usuário abriu (nome exato não confirmado): o MIDI BLE Connect só faz a ponte, e o app sintetizador não recebeu ou não tocou o MIDI; a causa **não foi diagnosticada**. Também ocorreu uma vez de a placa não aparecer na lista do celular nem no scan do PC até o EN; a causa **não foi comprovada** (hipótese: conexão anterior ainda ativa). O som no celular continua **não verificado**.

### Instrumento no PC pelo cabo (2026-11-27)
`dev.ps1 pc-synth -Port COM3 -Seconds 120` com o firmware final: 560 mensagens MIDI espelhadas na serial e tocadas no Microsoft GS Wavetable Synth, 0 linhas malformadas. O usuário ouviu as cordas "muito bem, tudo certo" (acorde de teste e instrumento) e **não relatou nota presa**. É verificação de ouvido, sem medida de latência. A folga de pilha da `midi_tx` com o espelho ligado continua **não medida**.

### Volume "−" e "+" (2026-11-27)
Depois de o usuário corrigir a ligação do lado direito da protoboard, o log de entrada registrou 3 apertos limpos de `button 7` ("−") e 3 de `button 8` ("+") no firmware de teste (`hw-flash`). A mudança no volume MIDI (CC 7) **não foi observada** nesta captura, por falta de host conectado.

### Buzzer (2026-11-27, verificação de ouvido pelo usuário)
- O buzzer não soava porque o fio estava no **GPIO 33**, não no 26. Descoberto com um teste de tom pino a pino (feito para isso, fora do repositório); o padrão do projeto passou a ser o GPIO 33.
- A 50 % de duty o som estava alto demais; com `SEVENCHORD_BUZZER_DUTY_PERCENT=8` o usuário avaliou o volume como "perfeito", e a palhetada como "muito boa". É uma avaliação subjetiva, sem medida de nível sonoro.

### Defeitos de montagem achados
1. O GND da protoboard não estava ligado ao GND da ESP32: botões e joystick sem referência (ADC preso em 4095). Corrigido na montagem.
2. Os 7 botões de acorde estavam com as pernas no sentido errado da fileira (sempre fechados, pinos lendo 0 em repouso). Corrigido girando 90°.
3. "−" e "+": ainda sem solução.

### Calibração
O centro do eixo Y medido (≈ 1835) difere do padrão (2048). `CONFIG_SEVENCHORD_STRUM_CENTER=1835` foi fixado em `sdkconfig.defaults`. Zona morta, histerese e velocidades **não foram alterados** (não houve medição que os justifique) e a palhetada completa (zonas e velocity) **não foi observada** em hardware nesta sessão.

## 0. Antes de gravar
1. `.\scripts\dev.ps1 ports` — a ponte CP2102 deve aparecer em uma porta COM.
2. `.\scripts\dev.ps1 chip-info -Port COMx` (somente leitura) — confirmar ESP32-D0WD-V3 e Flash de 4 MB. Em uma placa diferente, ajustar `CONFIG_ESPTOOLPY_FLASHSIZE_*`.
3. `.\scripts\dev.ps1 build` e `.\scripts\dev.ps1 flash -Port COMx`, depois `monitor` (terminal interativo).
4. Esperado no log: versão, tabela de acordes, `instrument ready`, `advertising as SevenChord` e um tom grave de "desconectado" no buzzer.

Observação: o firmware padrão **não** liga o autoteste do BLE
(`SEVENCHORD_BLE_SELFTEST`); o modo instrumento está ativo. Ligue o autoteste
apenas para reproduzir a validação do enlace descrita no `setup.md`.

## 1. Ligações elétricas a conferir
| Item | Conferir | OK |
|---|---|---|
| Teclas Dó..Si (GPIO 13, 14, 4, 16, 17, 18, 19) | cada tecla liga o pino ao GND; solto = nível alto (pull-up interno) | ☐ |
| Volume − / + (GPIO 23 / 27) e botão do joystick (GPIO 25) | idem | ☐ |
| Joystick eixo Y (GPIO 35) e X (GPIO 34) | módulo alimentado em **3,3 V**; repouso perto de meia escala | ☐ |
| Buzzer passivo (GPIO 33; a proposta era o 26) | gera tom no bipe de inicialização | ☐ |
| Sensor de impacto (GPIO 39), opcional | polaridade da saída (ver `SEVENCHORD_HIT_IMPACT_ACTIVE_LOW`) | ☐ |
| MPU-6050 (GPIO 21/22), opcional | alimentado em 3,3 V, endereço 0x68 (AD0 em GND) | ☐ |

## 2. Calibração do joystick
Ligar `SEVENCHORD_DIAG_INPUT_LOG` (`idf.py menuconfig` > SevenChord > Features),
recompilar e gravar. O log mostra `y_raw`, `y_filtered`, `x_raw` e erros do ADC a
cada ~200 ms.

1. **Repouso:** com o joystick solto, registrar o mínimo e o máximo de `y_raw` por 60 s. Ajustar `SEVENCHORD_STRUM_CENTER` para o valor médio.
2. **Zona morta:** `SEVENCHORD_STRUM_DEAD_ZONE` deve ser maior que a metade da oscilação em repouso, com folga, e menor que a deflexão mínima desejada para disparar a primeira corda.
3. **Histerese:** `SEVENCHORD_STRUM_HYSTERESIS` ≈ a oscilação pico a pico em repouso; deve caber na zona morta e em uma zona (o firmware recusa a tarefa e explica se não couber).
4. **Filtro:** aumentar `SEVENCHORD_STRUM_IIR_SHIFT` se o ruído ainda disparar cordas; cada passo adiciona atraso (aprox. 2^n ms a 1 kHz).
5. **Curso:** empurrar até o fim para baixo e para cima e conferir que as seis cordas disparam em cada sentido (baixo: graves → agudas; cima: o inverso). Se algum lado não chegar à última zona, reduzir a zona morta ou a histerese.
6. **Velocidade:** palhetar devagar e depressa; ajustar `SEVENCHORD_STRUM_SPEED_MIN_X10`/`MAX_X10` (décimos de código por ms) e `VEL_MIN`/`VEL_MAX` até que a dinâmica soe natural. Conferir os valores de velocity no monitor MIDI.
7. Desligar `SEVENCHORD_DIAG_INPUT_LOG` ao terminar.

| Parâmetro | Valor inicial | Valor ajustado |
|---|---|---|
| Centro (código) | 2048 | |
| Oscilação em repouso, pico a pico (códigos) | — | |
| Zona morta (meia largura) | 300 | |
| Histerese | 60 | |
| `IIR_SHIFT` | 1 | |
| Velocidade mínima / máxima (códigos/ms × 10) | 10 / 200 | |
| `VEL_MIN` / `VEL_MAX` | 20 / 127 | |

## 3. Ruído do ADC (critério de risco da §3.3.11)
Com o log de diagnóstico, joystick solto, 5 minutos em cada condição.

| Condição | `y_raw` mín. | `y_raw` máx. | Pico a pico | Erros de leitura do ADC |
|---|---|---|---|---|
| BLE desconectado | | | | |
| BLE conectado, notificações ligadas | | | | |
| BLE enviando (tocando) | | | | |

## 4. Latência de entrada até o transporte
Ligar `SEVENCHORD_DEBUG_LATENCY_PIN` (GPIO 32 por padrão). O pino sobe quando um
evento de entrada é produzido (cruzamento de zona ou tecla pressionada) e desce
depois que a mensagem MIDI foi entregue ao transporte BLE. A largura do pulso é a
latência do firmware; **o intervalo de conexão BLE acrescenta o resto** e depende do
host. Meta a validar da §3.3.8: até 30 ms entre o cruzamento de zona e o envio.

1. Canal 1 do analisador no GPIO 32; canal 2 no sinal do joystick (ou em um GPIO ligado ao botão).
2. Capturar ao menos 50 eventos por cenário e registrar mínimo, mediana, máximo e o percentil 95.

| Cenário | Eventos | Mín. (ms) | Mediana (ms) | P95 (ms) | Máx. (ms) | ≤ 30 ms? |
|---|---|---|---|---|---|---|
| Tecla em modo BUTTON | | | | | | |
| Palhetada para baixo | | | | | | |
| Palhetada para cima | | | | | | |
| Com `IIR_SHIFT` ajustado | | | | | | |
| Host: __________ (intervalo de conexão: ___ ms) | | | | | | |

## 5. Teste de 30 minutos sem nota presa
Uso contínuo no modo instrumento, incluindo mudanças de modo, de acorde, de
volume e **desconexões e reconexões** do host. Ligar `SEVENCHORD_DIAG_INPUT_LOG` para
ver, a cada 10 s, os contadores da fila MIDI (`dropped`, `cancelled`, `overflow`).
`overflow` deve permanecer em 0.

| Item | Resultado |
|---|---|
| Duração total (min) | Rodada 1: 2100 s capturados, 24,8 min com link ativo, maior trecho contínuo 15,1 min. **30 min contínuos não atingidos** |
| Desconexões/reconexões forçadas | Nenhuma forçada por mim; houve 2 quedas por brown-out (rodada 1) e 6 (rodada 2) |
| Notas presas observadas no host (nº e circunstância) | Não medido (sem sintetizador no host) |
| `overflow` final | 0 (todas as rodadas) |
| `dropped` / `cancelled` finais | rodada 1, último boot: 0 / 6942 |
| Pilha livre mínima por tarefa (B), ver §7 | midi_tx 1436, chord_engine 1960, feedback 2404, bench 2048 |

## 6. Critérios de aceitação (README §3.3.11)
| Critério | PC (host) | Simulador | Placa | Observação |
|---|---|---|---|---|
| (a) As 7 teclas geram os acordes maiores esperados | ✔ testes de host | ✔ (cordas e acordes) | Não medido (componente ausente) | |
| (b) Nenhuma nota presa em 30 min e após desconexão/reconexão | ✔ tempestades e transporte parado/congestionado | ✔ queda e reconexão | **Não atingido**: 30 min contínuos não foram alcançados (maior trecho 15,1 min; brown-outs) | ver "Resultados" |
| (c) Latência de palhetada medida e comparada a 30 ms | n/a | n/a | Não medido (sem instrumento); só a latência interna foi medida | ver "Resultados" |
| (d) O host reconhece o BLE MIDI e toca o acorde, com Program Change e volume por "−" e "+" | n/a | ✔ CC 7 e Program Change no fluxo | Parcial: CC 123, Program Change, CC 7 e notas conferidos no nRF Connect; som não ouvido | sem app sintetizador |
| (e) O buzzer sinaliza o modo e o estado da conexão | n/a | ✔ (log) | Não medido (componente ausente); o erro de frequência do LEDC foi corrigido | |

## 7. Prioridades, núcleos, pilhas e filas (valores iniciais)
Os valores de `main/sc_config.h` são **iniciais**. O log de diagnóstico (`SEVENCHORD_DIAG_INPUT_LOG`, ligado no perfil de bancada) mostra a
pilha livre de todas as tarefas registradas a cada 10 s. Reduzir pilhas só com margem. (A linha
seguinte era do roteiro original e ficou sem uso.)

| Tarefa | Núcleo | Prioridade | Pilha (B) | Pilha livre medida (B) | Ajuste |
|---|---|---|---|---|---|
| `strum` | 1 | 6 | 4096 | Não medido (componente ausente) | |
| `scan_buttons` | 1 | 5 | 3072 | Não medido (componente ausente) | |
| `hit` (opcional) | 1 | 5 | 4096 | Não medido (componente ausente) | |
| `chord_engine` | qualquer | 4 | 4096 | 1960 B (modo de bancada) | sem alteração |
| `midi_tx` | qualquer | 4 | 4096 | 1436 B (modo de bancada) | sem alteração |
| `feedback` | qualquer | 2 | 3072 | 2404 B (modo de bancada) | sem alteração |

Filas: `q_button` 16, `q_gesture` 32, `q_link` 4 e a fila de transmissão `sc_txq` de 64
posições (16 reservadas). Registrar aqui qualquer aviso `queue full` visto no log.

## 8. Roteiro da demonstração (README §3.3.12)
| Passo | Esperado | OK |
|---|---|---|
| Preparação: carregar celular/PC, app sintetizador BLE-MIDI, cabo USB de dados, carregador; gravar o firmware | | ☐ |
| Ligação | tom grave de "desconectado" no buzzer | ☐ |
| Pareamento/conexão pelo celular ou PC | tom agudo de "conectado"; o host habilita as notificações | ☐ |
| Modo BUTTON (botão do joystick, 2 bipes): apertar as 7 teclas | acorde no host e arpejo no buzzer | ☐ |
| Modo STRUM (1 bipe): escolher um acorde e palhetar para cima e para baixo | cordas na ordem certa, com dinâmica | ☐ |
| Volume "−" e "+" | volume muda no host | ☐ |
| Desconectar e reconectar o host durante uma nota | nenhuma nota fica presa | ☐ |
| Plano B: BLE falhou | buzzer em arpejo e vídeo curto de uma execução anterior | ☐ |

## 9. Opcionais (só se os componentes existirem)
| Item | Procedimento | Resultado |
|---|---|---|
| Sensor de impacto | ligar `SEVENCHORD_HIT_IMPACT`, conferir a polaridade e o período refratário; um impacto deve tocar o acorde escolhido (modo STRUM) | |
| MPU-6050 | ligar `SEVENCHORD_HIT_MPU6050`; no boot, esperar `MPU-6050 ready`; ajustar limiar e pico máximo em mg | |

O driver do MPU-6050 foi escrito pelo mapa de registradores do datasheet e **não foi
validado em hardware**; se `WHO_AM_I` não for 0x68 (clones), o recurso se desliga e o
motivo aparece no log.
