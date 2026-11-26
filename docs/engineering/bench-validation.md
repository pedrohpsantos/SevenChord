# Validação de bancada

Roteiro para validar o instrumento na placa (ESP32 DevKit V1) e preencher as
tabelas abaixo. **Todas as tabelas estão em branco de propósito:** o firmware
foi desenvolvido sem a placa conectada, então nenhuma medição de latência,
ruído de ADC, ajuste de joystick ou teste de longa duração foi feita. O que já
foi verificado em PC e no simulador está em `setup.md`.

**Ordem de uso na primeira sessão com a placa:** seção 0, depois 1, 2, 3, 4, 5 e 8; as
seções 6, 7 e 9 consolidam critérios, ajustam valores e tratam os opcionais.

Ferramentas: `.\scripts\dev.ps1` (ver `DEVELOPMENT.md`), nRF Connect (ou outro
monitor BLE/MIDI), um celular ou PC com sintetizador BLE-MIDI, e, para a
latência, um analisador lógico ou osciloscópio.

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
| Buzzer passivo (GPIO 26) | gera tom no bipe de inicialização | ☐ |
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
| Duração total (min) | |
| Desconexões/reconexões forçadas | |
| Notas presas observadas no host (nº e circunstância) | |
| `overflow` final | |
| `dropped` / `cancelled` finais | |
| Pilha livre mínima por tarefa (B), ver §7 | |

## 6. Critérios de aceitação (README §3.3.11)
| Critério | PC (host) | Simulador | Placa | Observação |
|---|---|---|---|---|
| (a) As 7 teclas geram os acordes maiores esperados | ✔ testes de host | ✔ (cordas e acordes) | ☐ | |
| (b) Nenhuma nota presa em 30 min e após desconexão/reconexão | ✔ tempestades e transporte parado/congestionado | ✔ queda e reconexão | ☐ (§5) | |
| (c) Latência de palhetada medida e comparada a 30 ms | n/a | n/a | ☐ (§4) | |
| (d) O host reconhece o BLE MIDI e toca o acorde, com Program Change e volume por "−" e "+" | n/a | ✔ CC 7 e Program Change no fluxo | ☐ | enlace BLE e notificações já validados com o nRF Connect |
| (e) O buzzer sinaliza o modo e o estado da conexão | n/a | ✔ (log) | ☐ | |

## 7. Prioridades, núcleos, pilhas e filas (valores iniciais)
Os valores de `main/sc_config.h` são **iniciais**. Com o log de diagnóstico, anotar a
pilha livre da tarefa `midi_tx` e, se necessário, de outras (adicionar
`uxTaskGetStackHighWaterMark` temporariamente). Reduzir pilhas só com margem.

| Tarefa | Núcleo | Prioridade | Pilha (B) | Pilha livre medida (B) | Ajuste |
|---|---|---|---|---|---|
| `strum` | 1 | 6 | 4096 | | |
| `scan_buttons` | 1 | 5 | 3072 | | |
| `hit` (opcional) | 1 | 5 | 4096 | | |
| `chord_engine` | qualquer | 4 | 4096 | | |
| `midi_tx` | qualquer | 4 | 4096 | | |
| `feedback` | qualquer | 2 | 3072 | | |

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
