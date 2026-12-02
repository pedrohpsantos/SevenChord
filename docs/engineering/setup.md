# Registro do setup inicial

Data de execução: 2026-11-19. Diferencia o que **foi executado** do que é
apenas **recomendado**.

## Ambiente (executado)
| Item | Valor |
|---|---|
| Sistema | Windows 11 Pro 10.0.26300, PowerShell 7.7.0 (Git Bash usado em operações de arquivo/Git) |
| ESP-IDF | v5.5.6 (`git describe --tags --exact-match` = `v5.5.6`), em `C:\Espressif\frameworks\esp-idf-v5.5.6` |
| Python | 3.12.10 (venv do ESP-IDF: `%USERPROFILE%\.espressif\python_env\idf5.5_py3.12_env`) |
| CMake | 3.30.2 (instalado pelo ESP-IDF) |
| Ninja | 1.12.1 (instalado pelo ESP-IDF) |
| Compilador Xtensa | `xtensa-esp-elf-gcc` 14.2.0 (crosstool-NG esp-14.2.0_20260121) |
| IDF Component Manager (`compote version`) | 2.5.2 |
| esptool (`esptool.py version`) | 4.13.0 |
| Compilador de host | gcc 16.2.0 (MSYS2 mingw64) |
| Git | 2.56.0.windows.4 |
| Portas seriais | COM3 (CP2102, após instalar o driver; antes, nenhuma porta) |

Antes do setup, ESP-IDF, CMake, Ninja e a toolchain Xtensa não estavam instalados.

## Passos executados
1. Hash SHA-256 e mtime dos arquivos acadêmicos na origem (`trabalho-2-2026-2\SevenChord`), cópia para este repositório e nova verificação: origem inalterada e cópia idêntica. Nenhum comando Git rodou no repositório de origem.
2. Clone do ESP-IDF v5.5.6 (`--depth 1 --recursive --shallow-submodules`) e `install.ps1 esp32`.
3. Core e testes de host; projeto ESP-IDF mínimo; integração do `ble_midi` (ver a sequência de commits no Git).

## Validações executadas
| Verificação | Resultado |
|---|---|
| Testes de host (`ctest`), gcc 16.2 com `-Wall -Wextra -Wpedantic -Werror` | PASS (1/1) |
| Teste de mutação manual (troca de `<` por `<=` na validação do core) | testes falharam, como esperado; alteração revertida |
| `idf.py set-target esp32` + `idf.py build` **sem BLE** | PASS, 0 avisos; `sevenchord.bin` 0x27b80 bytes |
| `idf.py set-target esp32` + `idf.py build` **com BLE** | PASS, 0 avisos; `sevenchord.bin` 0x2db50 bytes (82% da partição livre) |
| `sdkconfig` contém `CONFIG_IDF_TARGET="esp32"` e `CONFIG_FREERTOS_HZ=1000` | PASS |
| `sdkconfig` contém `CONFIG_BT_ENABLED`, `CONFIG_BT_NIMBLE_ENABLED`, `CONFIG_BLE_CONN_MGR_ROLE_PERIPHERAL`, `CONFIG_BLE_MIDI_PROFILE` | PASS |
| `espressif__ble_midi`, `espressif__ble_conn_mgr` e `bt` em `build_components`; `main` os lista em `REQUIRES` | PASS |
| `libespressif__ble_midi.a` gerada, com símbolos `esp_ble_midi_profile_init` etc. | PASS |
| `idf.py build` com pinagem, Flash 4 MB, `sevenchord_ble_start()` e serviço GATT via `esp_ble_conn_add_svc` | PASS, 0 avisos; `sevenchord.bin` 0x7c830 bytes (51% da partição livre) |
| `CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y` / `CONFIG_ESPTOOLPY_FLASHSIZE="4MB"` no `sdkconfig` gerado | PASS (4 MB confirmado por `flash_id`) |
| `esp_ble_conn_add_svc`, `esp_ble_conn_start`, `esp_ble_midi_on_bep_received`, `ble_hs_init`, `nimble_port_init` presentes no `build/sevenchord.elf` (`nm`) | PASS |
| Detecção de porta serial (`scripts/dev.ps1 ports`) | primeira vez: ponte CP2102 com erro 28 (sem driver); depois do driver: COM3, status OK |

### Alcance da validação BLE
Provado (compilação e ligação): o componente foi resolvido, compilado e o
`main` o usa via `REQUIRES`. `app_main` chama `sevenchord_ble_start()`, que
inicia o `ble_conn_mgr`, registra o serviço GATT, inicializa o perfil e inicia
o anúncio; os símbolos `esp_ble_conn_add_svc`, `esp_ble_conn_start`,
`esp_ble_midi_on_bep_received`, `esp_ble_midi_set_notify_enabled`,
`ble_hs_init` e `nimble_port_init` estão **ligados no executável** (`nm` no
`.elf`), ou seja, a pilha NimBLE entrou no firmware.
**Não provado (exige a placa e um celular ou PC):** que o anúncio realmente
ocorre, que o host enxerga o dispositivo, pareamento, que a leitura vazia da
característica é aceita, envio de notas e latência. Nada disso foi executado.

### Achado e decisão: o `ble_midi` 0.1.0~2 não registra o serviço GATT sozinho
O README do componente cita `esp_ble_midi_svc_init()`/`esp_ble_midi_svc_deinit()`,
mas essas funções **não existem** no cabeçalho nem no código da versão 0.1.0~2
baixada (verificado por `grep`). `esp_ble_midi_profile_init()` apenas cria o
mutex e o estado interno. O exemplo oficial (branch `master`) usa `svc_init`,
então a versão publicada diverge do README e do exemplo.
**Decisão do grupo:** registrar o serviço pela aplicação com
`esp_ble_conn_add_svc()`, em `main/sevenchord_ble.c`, usando os UUIDs de
`esp_ble_midi.h` (serviço `03B80E5A-EDE8-4B33-A751-6CE34EC4C700`,
característica `7772E5DB-3868-4112-A1A9-F2669D106BF3`). A característica tem
propriedades Read, Write Without Response e Notify (a especificação BLE-MIDI
pede Read; o README do componente lista só as duas últimas). Escritas do host
vão para `esp_ble_midi_on_bep_received()`; a leitura devolve valor vazio
(`ble_conn_mgr` trata buffer nulo de tamanho zero, verificado no código-fonte,
não em execução). Notificações são ligadas e desligadas conforme o CCCD do
host (`esp_ble_midi_set_notify_enabled`) e desligadas na desconexão. É o
serviço registrado pela API pública do `ble_conn_mgr`, não uma implementação
própria sobre NimBLE.

## Dependências
| Dependência | Versão | Observação |
|---|---|---|
| `espressif/ble_midi` | `0.1.0~2` (exata) | pré-1.0; `idf >=4.3` |
| `espressif/ble_conn_mgr` | 1.3.6 (transitiva, `~1.*`) | fixada no `dependencies.lock` |
| `espressif/cmake_utilities` | 0.5.3 (transitiva) | fixada no `dependencies.lock` |

### Licença do `ble_midi` 0.1.0~2 (inspecionada no pacote baixado)
A listagem do Registry mostra "Custom" para esta versão, diferente das
anteriores (Apache-2.0). O pacote efetivamente baixado traz `license.txt`
com o texto integral da **Apache License 2.0** (11358 bytes, mesmo tamanho do
texto canônico) e os arquivos-fonte têm `SPDX-License-Identifier: Apache-2.0`
(`SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD`). Os
cabeçalhos do `ble_conn_mgr` também indicam Apache-2.0. **Conclusão (Fact,
sobre o pacote baixado):** Apache-2.0. Condições de redistribuição
relevantes: manter o aviso de licença e de copyright, indicar alterações
feitas nos arquivos e incluir uma cópia da licença ao redistribuir. O
repositório **não** versiona `managed_components/`; só o `dependencies.lock`.
A divergência de rótulo no Registry permanece sem explicação e não foi
investigada junto à Espressif.

## Problemas encontrados
- `export.ps1` executado dentro de `pwsh -Command` iniciado pelo Git Bash não deixou `idf.py` no PATH; no terminal PowerShell funcionou. Os comandos do ESP-IDF foram executados em PowerShell.
- Avisos do Git sobre CRLF/LF em `dependencies.lock` (gerado com CRLF) e `README.md`: `.gitattributes` normaliza para LF.
- O site da Silicon Labs bloqueou downloads por linha de comando (HTTP 403); o driver CP210x foi instalado manualmente pelo instalador oficial. Sem driver, a ponte aparecia com erro 28 e sem porta COM.

## Hardware (do setup)
A placa foi confirmada por inspeção visual e por leitura com a placa conectada
(ESP32 DevKit V1, ESP-WROOM-32, **ESP32-D0WD-V3 rev v3.1**, **Flash de 4 MB**,
ponte CP2102 na COM3, target `esp32`); detalhes e pinagem em
`hardware-assumptions.md`. O mapa de GPIO está em `main/sevenchord_pins.h`.

## Execução com a placa (2026-11-19)
| Passo | Resultado |
|---|---|
| Driver da ponte | instalado na máquina de desenvolvimento; porta COM3 (`scripts/dev.ps1 ports`: status OK) |
| `scripts/dev.ps1 chip-info -Port COM3` (somente leitura) | ESP32-D0WD-V3 rev v3.1, bicore, cristal 40 MHz; Flash 4 MB (fabricante `c4`, dispositivo `6016`), 3,3 V |
| `scripts/dev.ps1 flash -Port COM3` | gravou bootloader, tabela de partições e app (510000 bytes do app), "Hash of data verified" |
| Log serial do boot (12 s, leitura por pyserial) | ESP-IDF v5.5.6, app 0.1.0, revisão do chip v3.1, tabela de acordes C a B correta (ex.: C = 60 64 67), `app_main` retornou, NimBLE iniciou o anúncio e `advertising as SevenChord` |

Observação: o log mostra CPU a 160 MHz, o padrão do ESP-IDF; o chip suporta até
240 MHz e isso não foi alterado.

### Teste com um host BLE (2026-11-19, celular Android, nRF Connect)
Captura serial de 150 s sem reiniciar a placa, durante busca e conexão pelo app:
conectava ao "SevenChord" em um app de BLE. O log registrou
`sevenchord_ble: midi notifications enabled`. Isso mostra que um host
encontrou o dispositivo, descobriu a característica MIDI pelo UUID e escreveu
o CCCD para habilitar notificações, ou seja, o serviço GATT registrado com
`esp_ble_conn_add_svc` é visível e funciona nesse ponto.

**Captura de tela do host:** no app **nRF Connect** (Android), a equipe confirmou:
conectou pelo Bluetooth do celular. A tela mostrou o dispositivo "SEVENCHORD"
com estado **CONNECTED** e **BONDED** (pareado), os serviços Generic Access
(0x1800), Generic Attribute (0x1801) e o serviço desconhecido
`03b80e5a-ede8-4b33-a751-6ce34ec4c700` (BLE-MIDI), com a característica
`7772e5db-3868-4112-a1a9-f2669d106b...` (UUID truncado na tela), propriedades
**NOTIFY, READ, WRITE NO RESPONSE** e o descritor CCCD (0x2902) com
"Notifications enabled". Isso confirma, do lado do host, o serviço, as
propriedades e a habilitação das notificações.

**Limites desta evidência:** o log serial capturado não trouxe `host connected`
nem `host disconnected`. Hipótese (não verificada): como a conexão foi feita
pelo Bluetooth do celular antes de abrir o app, ela começou antes da captura
(que só viu a habilitação das notificações) e a captura terminou antes de
desconectar. O campo "Value" da característica aparece vazio na tela, o que é
compatível com a leitura vazia projetada, mas não prova que um Read foi
executado. O pareamento ("BONDED") não aparece no log do firmware. Nenhuma nota
MIDI foi enviada (o firmware ainda não envia), nenhum app de MIDI foi testado
e a latência não foi medida.

## Validação do enlace BLE MIDI com autoteste (2026-11-19)
Firmware com `CONFIG_SEVENCHORD_BLE_SELFTEST=y` (diagnóstico em
`main/sevenchord_ble.c`, ligado em `sdkconfig.defaults`): ao habilitar as
notificações, envia um acorde de Dó maior (Note On 60, 64, 67, velocity 100) e
o Note Off 500 ms depois; registra toda mensagem MIDI escrita pelo host e toda
leitura da característica. Teste com o app nRF Connect (Android), conexão pelo
celular, log serial capturado por pyserial (COM3).

| Verificação | Evidência | Resultado |
|---|---|---|
| Anúncio e conexão | `advertising as SevenChord`, `host connected` | PASS |
| Read da característica | `read request on MIDI characteristic` após a conexão (2 vezes); o app não mostrou erro | PASS |
| Notificações habilitadas | `midi notifications enabled` (CCCD escrito pelo host) | PASS |
| Firmware para o host (Note On/Off) | log: `C major chord note on sent (60 64 67)` e `note off sent`, 3 notificações cada, sem erro de envio; no app, Value `B4-82-80-43-00` = Note Off, nota 67 (0x43), velocity 0, a última mensagem do acorde | PASS |
| Host para o firmware (escrita) | escrita de `80 80 90 3C 64` (Write without response); log: `host midi ts=0 len=3 status=0x90 data1=60 data2=100` | PASS |
| Desconexão | `midi notifications disabled`, `host disconnected` e o anúncio reiniciou | PASS |

Observações:
- Na primeira sessão o app mostrava "BONDED"; após regravar a placa e remover o pareamento antigo, as sessões seguintes ficaram "NOT BONDED" e tudo funcionou sem pareamento. O firmware não configura segurança. Hosts que exigem pareamento (por exemplo alguns de Apple) não foram testados.
- O Value mostrado pelo nRF Connect só prova a recepção de uma notificação (a última); as demais foram contadas pelo log do firmware, não pelo celular.
- O log do boot tem uma "read request" interna em ~0,77 s, antes do anúncio: é o `ble_conn_mgr` consultando o valor inicial, não um host.

**Ainda não comprovado:** som real em um app sintetizador BLE-MIDI (ninguém ouviu o
acorde), host de PC ou iOS/macOS, pareamento/segurança, e a **latência** (exige
GPIO de depuração e analisador lógico ou osciloscópio; a meta de 30 ms do README
§3.3.8 segue sem medição).

## Firmware do instrumento, sem a placa (2026-11-26)
A placa **não** estava conectada nesta etapa. Tudo abaixo foi verificado no PC e
no simulador QEMU da Espressif; nada foi medido ou gravado na placa.

### Ambiente acrescentado
| Item | Valor |
|---|---|
| QEMU (`idf_tools.py install qemu-xtensa`) | `qemu-xtensa` esp_develop_9.2.2_20260417, em `%USERPROFILE%\.espressif\tools\qemu-xtensa` |
| Compilação em `idf.py` | ESP-IDF v5.5.6, alvo `esp32` |

### O que foi implementado
Núcleo puro (`sc_strum`, `sc_engine`, `sc_midi` com a fila `sc_txq`, `sc_arp`,
`sc_debounce`, `sc_hit`), tarefas (`scan_buttons`, `strum`, `chord_engine`,
`midi_tx`, `feedback`, `hit` opcional), controlador único do buzzer, Kconfig
completo, autoteste BLE desligado por padrão e perfil de simulação. Detalhes e
desvios da proposta em `architecture.md`.

### Verificações executadas
| Verificação | Comando | Resultado |
|---|---|---|
| Testes de host (6 executáveis, ~1850 linhas de teste) | `.\scripts\dev.ps1 test` | 100% (core, strum, midi, engine, arp, input) |
| Mutações manuais (hist. da palhetada, silêncio ao trocar de modo, limite superior de volume, CC 123 ao reconectar) | edição temporária, revertida | os testes falharam em cada uma, como esperado |
| Firmware padrão (BLE ligado) | `.\scripts\dev.ps1 build` | PASS, 0 avisos; `sevenchord.bin` 0x86470 bytes (48% da partição livre) |
| Firmware com todos os recursos opcionais ligados (hit por impacto e MPU-6050, pino de latência, diagnóstico, autoteste BLE) | `idf.py -B build-variant` com defaults + opções | PASS, 0 avisos; 0x8bd20 bytes |
| Perfil de simulação | `.\scripts\dev.ps1 sim-build` | PASS, 0 avisos; 0x2af80 bytes |
| Simulação no QEMU (3 execuções) | `.\scripts\dev.ps1 sim` | PASS nas três: boot, tarefas, fluxo MIDI sem nota presa, sem queda, sem linha de erro |
| Oráculo da simulação | `.\scripts\dev.ps1 sim-check -LogFile` com logs adulterados | falhou, como deveria, para: CC 123 removido, um Note Off removido (nota presa fechada tarde), Note Off sem Note On, nota ativa no fim e linha de erro |

A simulação roda o firmware real (tarefas, filas, motor, `midi_tx`, arpejador,
feedback) com entrada roteirizada, e o `midi_tx` registra cada mensagem MIDI que
transmitiria (`SIM tx`) e cada uma que o estado de link caído segurou (`SIM skip`).
O script reproduz esses logs num modelo **pessimista** de sintetizador: o host não
é assumido como silenciando as notas quando o link cai.

**Por que `NoteOn` é maior que `NoteOff` e mesmo assim passa.** Exemplo de uma
execução (os números variam entre execuções por causa da temporização do QEMU):
`NoteOn=119 NoteOff=113 ... ClosedByNoteOff=113 ClosedByCC123=6 OffLostToLinkDown=6`.
A diferença (6, 12 ou 11 nas execuções vistas) são notas que estavam tocando quando
o link caiu: depois da queda o firmware ainda gera os Note Off, mas o `midi_tx` não
os transmite (não há host para recebê-los). No modelo pessimista essas notas
continuam soando até a reconexão, quando o firmware envia **CC 123 (All Notes Off)**
e as fecha. A diferença **não** vem de notas fechadas pelo fim do script. O oráculo
agora contabiliza explicitamente, e falha se a conta não fechar:

`NoteOn = fechadas por Note Off + fechadas por CC 123 + ativas no fim`, com `ativas no fim = 0`.

Também falha se: o CC 123 nunca foi exercitado (nenhuma nota atravessou uma queda de
link), se uma nota ficou presa com o link ativo e só foi fechada depois por um CC 123,
se houve Note Off para nota que não soava, ou se faltam as linhas esperadas.

O script cobre: queda e reconexão do link, acorde trocado com cordas soando,
retoque da mesma corda, volume até os extremos, troca de modo com notas
ativas, timeout de tecla segurada, Hit e uma tempestade de gestos e teclas mais
rápida do que o motor drena.

### O que a simulação **não** prova
O QEMU não emula Bluetooth, ADC nem LEDC. O perfil desliga esses drivers e usa
logs no lugar do transporte BLE e do buzzer. Logo, **não** foram verificados no
simulador: a leitura real do ADC, a ISR de GPIO, o PWM do buzzer, o BLE e a
latência. Esses itens estão em `bench-validation.md`.

### Correção de um defeito achado pelos testes
Uma versão anterior da fila `sc_txq` perdia Note Off, CC e Program Change numa
simulação com o consumidor lento. Os testes de tempestade com transporte
congestionado e parado detectaram o problema (`overflow` diferente de zero). A
fila passou a cancelar o Note On pendente quando chega seu Note Off, juntar
mensagens de valor e colapsar All Notes Off redundantes; depois disso `overflow`
ficou em 0 em todos os cenários.

## Sessão de bancada com a placa nua (2026-11-26)
Resultados completos, com os números e o que não foi medido, em
`bench-validation.md` ("Resultados da sessão de bancada"). Resumo:

- Placa lida (ESP32-D0WD-V3 rev v3.1, 4 MB) e firmware de produção gravado; boot limpo com o motivo do reset registrado no log (`reset reason: power-on`).
- Como só a ESP32 estava montada, foi criado o **modo de bancada** (`profiles/sdkconfig.bench`, `dev.ps1 bench-build` e `bench-flash`), que exercita o caminho real motor, fila, `midi_tx` e BLE MIDI com um roteiro em loop. Os drivers de teclas, joystick e hit não rodam nesse modo.
- Com o celular (nRF Connect): CC 123, Program Change 0 e CC 7 = 100 ao habilitar as notificações; Note Off em lote, volume e notas conferidos nos prints. Fila sem perdas (`overflow=0`).
- **Dois defeitos achados pela bancada e corrigidos:** o relógio do LEDC (notas acima de ~976 Hz falhavam) e a medida de latência interna (máximo de 3,8 s era artefato).
- **O teste de 30 minutos contínuos não foi atingido:** a placa reiniciou por **brown-out** (2 vezes na rodada 1 e 6 na rodada 2), com a alimentação USB do notebook. Trocar cabo e porta e baixar a potência BLE para −6 dBm não resolveu (as duas mudanças foram feitas juntas). O detector de brown-out continua ligado.
- Não medidos: ligações elétricas, ADC, calibração do joystick, buzzer, hit (componentes ausentes), latência externa (sem instrumento), som em sintetizador e PC (o pareamento antigo do Windows impediu o teste).
- Ao final, o firmware de **produção** foi regravado na placa e inicia limpo.

Ferramentas adicionadas: `scripts/dev.ps1` (`bench-build`, `bench-flash`, `log`, `midi-monitor`), `tools/serial_capture.py` (captura serial com limite de tempo), `tools/ble_midi_monitor.py` e `tools/win_midi_monitor.py` (monitores no PC; ainda não usados com sucesso contra a placa).

## Não executado
- `erase-flash`, eFuses, Secure Boot e Flash Encryption.
- Tudo o que exige os componentes: ruído do ADC, calibração do joystick, validação do buzzer, das teclas, do hit por impacto e do MPU-6050, e o instrumento completo com entrada real (roteiro em `bench-validation.md`).
- Teste de 30 minutos contínuos (bloqueado por brown-out na fonte USB usada), latência externa (sem instrumento), som em app sintetizador e PC/iOS/macOS, e segurança/pareamento.
- Merge request e publicação do `main` no remoto.
