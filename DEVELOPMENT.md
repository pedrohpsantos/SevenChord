# Guia de desenvolvimento

Comandos para **PowerShell 7 no Windows 11**, o ambiente em que o setup foi
executado. Versões usadas estão registradas em
[`docs/engineering/setup.md`](docs/engineering/setup.md).

## Início rápido
Com o ESP-IDF v5.5.6 instalado (seções abaixo), a partir da raiz do repositório e **no PowerShell** (o `dev.ps1` não roda no Git Bash):
```powershell
.\scripts\dev.ps1 all            # versões + testes de host + firmware (deve terminar sem avisos)
.\scripts\dev.ps1 sim-build      # perfil de simulação (precisa do QEMU, ver "Simulação")
.\scripts\dev.ps1 sim            # roda o QEMU e confere o fluxo MIDI: deve terminar em PASS
```
Com a placa ligada, a sessão de bancada começa por `.\scripts\dev.ps1 ports` e segue o roteiro de [`docs/engineering/bench-validation.md`](docs/engineering/bench-validation.md).

| Quero… | Onde |
|---|---|
| Gravar a versão de uso diário no falante | `./scripts/dev.ps1 speaker-flash -Port COM3` |
| Localizar testes físicos, fotos e evidências | [Índice de engenharia](docs/engineering/README.md) |
| Entender o que está implementado e os parâmetros | [`docs/engineering/architecture.md`](docs/engineering/architecture.md) |
| Saber o que foi verificado (PC, QEMU, placa) | [`docs/engineering/setup.md`](docs/engineering/setup.md) |
| Validar na bancada (calibração, latência, 30 min, demonstração) | [`docs/engineering/bench-validation.md`](docs/engineering/bench-validation.md) |
| Ligações e suposições de hardware | [`docs/engineering/hardware-assumptions.md`](docs/engineering/hardware-assumptions.md) |
| O que falta | [`docs/engineering/next-steps.md`](docs/engineering/next-steps.md) |

## Pré-requisitos
- Git, Python 3.12 (o instalador do ESP-IDF cria o seu próprio venv).
- Para os testes de host: um compilador C. Foi usado o gcc do MSYS2 (`C:\msys64\mingw64\bin\gcc.exe`); CMake e Ninja vêm do ESP-IDF.
- Conexão com a internet na primeira instalação e na primeira resolução de dependências.

## Instalar o ESP-IDF v5.5.6
```powershell
New-Item -ItemType Directory -Force C:\Espressif\frameworks
git clone -b v5.5.6 --recursive --depth 1 --shallow-submodules https://github.com/espressif/esp-idf.git C:\Espressif\frameworks\esp-idf-v5.5.6
C:\Espressif\frameworks\esp-idf-v5.5.6\install.ps1 esp32
```

## Inicializar o ambiente (toda nova sessão)
```powershell
. C:\Espressif\frameworks\esp-idf-v5.5.6\export.ps1
idf.py --version
```

## Configurar o target
```powershell
idf.py set-target esp32
```
`set-target` recria o `sdkconfig` a partir de `sdkconfig.defaults`. Use-o após alterar `sdkconfig.defaults`.

## Compilar
```powershell
idf.py build
idf.py size
```
Saída principal: `build\sevenchord.bin`.

## Testes de host
```powershell
$env:PATH = "$env:PATH;C:\msys64\mingw64\bin"
cmake -S tests/host -B build-host -G Ninja -DCMAKE_C_COMPILER=C:/msys64/mingw64/bin/gcc.exe
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

## Script de desenvolvimento (`scripts/dev.ps1`)
Atalho para as tarefas comuns, sem precisar lembrar o `export.ps1`. Nunca executa `erase-flash`, eFuse, Secure Boot nem Flash Encryption.
```powershell
.\scripts\dev.ps1 check                       # versões das ferramentas
.\scripts\dev.ps1 ports                       # portas seriais e ponte USB-UART (com status do driver)
.\scripts\dev.ps1 test                        # testes de host (CMake + CTest)
.\scripts\dev.ps1 build                       # firmware para esp32
.\scripts\dev.ps1 chip-info -Port COMx        # somente leitura: chip_id e flash_id
.\scripts\dev.ps1 flash -Port COMx            # grava (sem apagar a Flash inteira)
.\scripts\dev.ps1 monitor -Port COMx          # monitor serial (terminal interativo)
.\scripts\dev.ps1 all                         # check + test + build
```
Variáveis opcionais: `SEVENCHORD_IDF_PATH` (padrão `C:\Espressif\frameworks\esp-idf-v5.5.6`) e `SEVENCHORD_HOST_GCC_DIR` (padrão `C:\msys64\mingw64\bin`).

## Configurar o firmware (menuconfig)
```powershell
. C:\Espressif\frameworks\esp-idf-v5.5.6\export.ps1
idf.py menuconfig
```
O menu **SevenChord** reúne recursos (BLE, autoteste, hit por impacto ou MPU-6050, pino de latência, log de diagnóstico), pinos e calibração; os padrões e o significado de cada opção estão em `docs/engineering/architecture.md`. As alterações vão para o `sdkconfig` (não versionado); para torná-las padrão, edite `sdkconfig.defaults` e rode `idf.py set-target esp32` (recria o `sdkconfig`).

## Simulação (QEMU da Espressif)
O simulador roda o firmware real (tarefas, filas, motor, `midi_tx`, arpejador, feedback) com uma entrada roteirizada. Ele **não** emula Bluetooth, ADC nem LEDC, então valida a lógica e o fluxo MIDI, não os periféricos.
```powershell
python $env:IDF_PATH\tools\idf_tools.py install qemu-xtensa   # uma vez; baixa o QEMU oficial
.\scripts\dev.ps1 sim-build
.\scripts\dev.ps1 sim
```
`sim` imprime as estatísticas do fluxo MIDI e termina com `PASS` ou uma lista de `FAIL`. O log fica em `build-qemu\sim-run.log`. O perfil usa `sdkconfig.defaults` mais `profiles/sdkconfig.qemu`, em `build-qemu\`.

## Variante com todos os recursos opcionais (só para checar a compilação)
```powershell
@"
CONFIG_SEVENCHORD_HIT_IMPACT=y
CONFIG_SEVENCHORD_HIT_MPU6050=y
CONFIG_SEVENCHORD_DEBUG_LATENCY_PIN=y
CONFIG_SEVENCHORD_DIAG_INPUT_LOG=y
CONFIG_SEVENCHORD_BLE_SELFTEST=y
"@ | Set-Content $env:TEMP\sdkconfig.allfeatures
idf.py -B build-variant -D SDKCONFIG=build-variant/sdkconfig "-DSDKCONFIG_DEFAULTS=sdkconfig.defaults;$($env:TEMP -replace '\','/')/sdkconfig.allfeatures" build
```

## Som no PC sem Bluetooth
O firmware espelha cada mensagem MIDI na serial USB (`~M ...`). `.\scripts\dev.ps1 pc-synth-test` confere o som do PC (cria `build-tools\venv` com versões fixas) e `.\scripts\dev.ps1 pc-synth -Port COM3 -Seconds 600` toca o instrumento no sintetizador do Windows. Não use junto com outro programa na mesma COM. O passo a passo do que depende de uma pessoa está em `docs/engineering/next-steps.md`.

## Qualidade e CI
`.\scripts\dev.ps1 verify` roda tudo que não precisa da placa: testes de host, testes com AddressSanitizer + UndefinedBehaviorSanitizer (clang), testes das ferramentas Python (pytest), `lint` (clang-format, clang-tidy no núcleo e ruff) e a cobertura do núcleo (falha abaixo de 98 % das linhas ou 95 % dos ramos). Cada uma também existe sozinha: `test`, `test-san`, `test-tools`, `lint`, `format-check`, `coverage`; `format` corrige a formatação. As ferramentas Python (inclusive o `clang-format`) ficam fixadas em `requirements-dev.txt` e são instaladas em `build-tools\venv`; o `clang-tidy` e o compilador clang dos sanitizers vêm do MSYS2 (`SEVENCHORD_CLANG_DIR`, padrão `C:\msys64\clang64\bin`).

O `.gitlab-ci.yml` roda os mesmos comandos no GitLab, só em merge requests, tags e execução manual (a turma ficou sem minutos de CI em 2026-11-27; sem eles, use `dev.ps1 verify`): formatação e lint, testes, sanitizers, cobertura, testes das ferramentas, build de todos os perfis do firmware e a simulação QEMU). `git config core.hooksPath .githooks` liga o hook que recusa commit com arquivo mal formatado. Regras de contribuição: `CONTRIBUTING.md`.

## Perfil só-cabo
`.\scripts\dev.ps1 cable-build` e `cable-flash -Port COM3` geram o firmware sem Bluetooth (`profiles/sdkconfig.cable`, `build-cable\`), com o arpejo do buzzer desligado (ficam os bipes de estado). Toque pelo PC com `.\scripts\dev.ps1 pc-synth -Port COM3 -Seconds 600`. Para voltar ao firmware padrão com BLE: `.\scripts\dev.ps1 flash -Port COM3`.

## Som local ao ligar

**Buzzer passivo da montagem atual.** Com o buzzer no D33 e GND, use `./scripts/dev.ps1 buzzer-flash -Port COM3`. O perfil combina síntese de três vozes, BLE e visor USB. O volume inicial é **40/127**, com oito unidades por aperto em + ou −. O timbre de piano acentua o começo da nota e perde brilho enquanto a tecla continua pressionada. O acorde toca as três alturas ao mesmo tempo. Ao reiniciar, a placa toca uma tríade curta. Segurar Dó deixa as três notas decaírem juntas. Segure o centro do joystick por 3 s e solte para iniciar o primeiro jingle.

O perfil autônomo do falante toca no D33 assim que a placa recebe energia. No modo **Acorde**, segurar Dó sustenta Dó, Mi e Sol juntos. O clique curto no joystick seleciona **Nota**, que toca apenas a fundamental. O clique longo alterna a palhetada. O volume das notas e dos bipes começa no teto digital (127). Cada pressão em − ou + altera oito unidades, entre 0 e 127. Reiniciar restaura o máximo.

**Escolha do transdutor.** Para o falante de 8 Ω e 0,5 W, use `profiles/sdkconfig.speaker` sobre `profiles/sdkconfig.local-audio`. Deixe o resistor em série entre D33 e o falante, com o retorno no GND. Para o buzzer passivo, use o perfil dedicado com o comando abaixo. O buzzer começa em 40/127 e o falante em 127/127. Desligue a alimentação antes de trocar a peça e conecte um transdutor por vez.

Para reproduzir um perfil atualizado em uma pasta de compilação antiga, guarde a configuração gerada antes de recompilar. O ESP-IDF conserva os valores dessa configuração.

```powershell
.\scripts\dev.ps1 buzzer-flash -Port COM3
```

### Gravação e uso do alto-falante

Para o alto-falante de 8 Ω com o resistor em série, acrescente `profiles/sdkconfig.speaker`. A ESP32 mistura três vozes no D33. Basta alimentar a placa pelo USB para tocar. Ao ligar, ouve-se uma breve tríade de teste (Dó5, Mi5 e Sol5). Segure Dó para sustentar as três notas juntas. Com a tecla pressionada, empurre o joystick para baixo para ouvir Dó menor (Dó5, Mi♭5 e Sol5). Ao soltar a tecla, as vozes param. Um clique curto alterna para o modo Nota. Um clique longo alterna a palhetada. Na palhetada, as seis zonas acionam fundamental, terça e quinta duas vezes na mesma oitava. Os botões de volume ajustam a amplitude digital da mistura. No perfil do falante, o ganho do acorde acompanha a folga até o pico de saída. Ao ligar, o volume começa no máximo (127). Desligue a placa antes de trocar o componente.

```powershell
idf.py -B build-speaker -D SDKCONFIG=build-speaker/sdkconfig.tone -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/sdkconfig.local-audio;profiles/sdkconfig.speaker' -p COM3 build flash
```

### Jingles no instrumento

Nos perfis de áudio local, incluindo o buzzer com BLE, mantenha o centro do joystick pressionado por **3 segundos** e solte. A primeira vez toca o refrão inteiro de *Bate o Sino* (12,8 s). A segunda toca a melodia de uma estrofe completa de *Noite Feliz* (25,2 s). Cada execução termina sozinha. Uma tecla musical interrompe a reprodução e os botões de volume continuam ativos. Clique curto alterna Nota/Acorde. Entre 0,7 s e menos de 3 s o botão alterna a palhetada. Os jingles tocam localmente e aparecem no visor USB. Para demonstrar dados BLE no celular, toque as teclas do instrumento.

A versão do falante usa um timbre mais rico em harmônicos tanto na nota individual quanto na tríade. Mantém o volume inicial em 127. O resistor em série continua necessário. Aumentar a potência disponível para a bobina além do limite do GPIO requer um estágio amplificador.

### Visor ao vivo

Com o perfil do alto-falante gravado, execute `.\scripts\dev.ps1 live-view -Port COM3` no PC e abra <http://127.0.0.1:8765>. O visor mostra a cifra, as vozes ativas no teclado e as funções das três notas da tríade. No modo Nota, mostra apenas a fundamental. A ESP32 produz o som mesmo com a página fechada. O servidor só abre a porta serial enquanto há uma página conectada. Encerre com Ctrl+C. Feche outros monitores seriais que estejam usando a mesma porta.

O [visor público do SevenChord](https://sevenchord-visor.vercel.app/) está disponível em produção. A pasta `web/` é um site estático. Na Vercel, selecione essa pasta como raiz, preset *Other*, sem comando de build e com a própria raiz como saída. Em HTTPS no Chrome ou Edge de computador, use **Conectar USB** e selecione a ponte CP2102 da placa. A leitura e a renderização acontecem no navegador, sem envio das notas a um servidor. Feche a aba do visor local para liberar a COM3 antes de abrir a conexão direta. O visor local continua disponível com o comando acima.

**Se o som estiver baixo ou ausente:** escute primeiro o acorde curto ao ligar. Depois segure Dó no modo Acorde e aperte +. Se o visor mostrar as três notas e continuar em silêncio, desligue a alimentação e confira o caminho D33 → resistor em série → falante → GND. A leitura digital de D33 no log de inicialização permite distinguir uma saída parada de uma saída que está comutando. O volume acústico também depende do falante, do resistor e de suas conexões.

## Perfil de hardware
`.\scripts\dev.ps1 hw-build` e `hw-flash -Port COM3` geram o firmware real (teclas, joystick, buzzer) com o log de entrada ligado (`profiles/sdkconfig.hw`, `build-hw\`): eventos de teclas e o ADC do joystick a cada 200 ms. Para calibrar. Regrave a produção com `flash` ao terminar.

## Modo de bancada e ferramentas de PC
Para validar o BLE MIDI e o motor com a placa nua (sem teclas, joystick nem buzzer):
```powershell
.\scripts\dev.ps1 bench-build                 # build-bench\, com sdkconfig.defaults + profiles/sdkconfig.bench
.\scripts\dev.ps1 bench-flash -Port COM3      # grava a build de bancada
.\scripts\dev.ps1 log -Port COM3 -Seconds 120 -Reset -LogFile bench.log   # captura serial com limite de tempo
```
Ao conectar um host e habilitar as notificações, um roteiro em loop (cordas, teclas, modo, volume e rajadas) passa pelo motor, pela fila e pelo BLE reais. O log de diagnóstico mostra a cada 10 s a fila, a latência interna e a pilha livre de cada tarefa. **Não grave a build de bancada como firmware final**: grave `.\scripts\dev.ps1 flash -Port COM3` (produção) ao terminar. Os perfis de bancada e de simulação ficam fora do `sdkconfig` padrão e não afetam o `build\`.

Monitores no PC (opcionais, exigem `bleak` num ambiente virtual e `SEVENCHORD_BLE_PYTHON` apontando para o Python dele):
- `tools/ble_midi_monitor.py`: cliente BLE bruto; o celular precisa estar desconectado.
- `tools/win_midi_monitor.py`: usa a pilha MIDI do Windows, quando o SevenChord está pareado como dispositivo MIDI Bluetooth.
Ambos têm limite de tempo e só leem. **Ainda não foram usados com sucesso contra a placa** (ver `docs/engineering/bench-validation.md`).

## Driver da ponte USB-UART (CP2102)
A placa usa um **CP2102** (VID 10C4, PID EA60). Sem o driver, o Windows mostra o dispositivo com erro (código 28) e **nenhuma porta COM aparece**; `.\scripts\dev.ps1 ports` avisa isso. Instale o driver CP210x Universal Windows da Silicon Labs (página oficial: https://www.silabs.com/developer-tools/usb-to-uart-bridge-vcp-drivers) com permissão de administrador, ou use Gerenciador de Dispositivos > "CP2102 USB to UART Bridge Controller" > Atualizar driver > Pesquisar automaticamente. Depois reconecte a placa e confirme com `.\scripts\dev.ps1 ports`. Use cabo USB **de dados**.

## Gravar e monitorar
A placa é uma ESP32 DevKit V1 (DOIT, 30 pinos, USB-C, ESP-WROOM-32). Com a placa na USB, primeiro descubra a porta e leia o chip (somente leitura), substituindo `COMx`:
```powershell
[System.IO.Ports.SerialPort]::GetPortNames()
esptool.py -p COMx chip_id
esptool.py -p COMx flash_id
```
Confirme revisão e tamanho da Flash (a placa do projeto foi lida em 2026-11-19: ESP32-D0WD-V3 rev v3.1, 4 MB, o que `sdkconfig.defaults` já reflete). Então (o firmware padrão é o instrumento: sobe as tarefas, anuncia como "SevenChord" e toca conforme teclas e joystick; o autoteste BLE só roda se `SEVENCHORD_BLE_SELFTEST` estiver ligado). **O instrumento completo ainda não foi validado na placa;** siga `docs/engineering/bench-validation.md`:
```powershell
idf.py -p COMx flash monitor
```
Sair do monitor: `Ctrl+]`. **Não use** `erase-flash`, nem comandos de eFuse, Secure Boot ou Flash Encryption sem decisão explícita do grupo.

## Gerenciador de componentes
```powershell
compote version
idf.py reconfigure
```
Se `compote` não existir, use `python -m idf_component_manager -h`. `managed_components/` é gerado e ignorado pelo Git; o `dependencies.lock` é versionado.

## Problemas comuns
- **`idf.py` não reconhecido:** o `export.ps1` não foi executado nesta sessão.
- **`sdkconfig` não reflete mudanças em `sdkconfig.defaults`:** apague `sdkconfig` e rode `idf.py set-target esp32`.
- **Cache do CMake inconsistente:** `idf.py fullclean` (apaga `build/`).
- **Porta COM não aparece:** instale o driver do conversor USB-UART da placa (CP2102, VID 10C4 PID EA60; ver a seção do driver acima) e use cabo USB **de dados**.
- **Falha ao baixar componentes:** verifique a rede/proxy e rode `idf.py reconfigure` de novo.
- **Compilador do host não encontrado:** ajuste o caminho do `-DCMAKE_C_COMPILER` ou instale um compilador C (por exemplo MSYS2 mingw-w64).
- **A placa reinicia com `Brownout detector was triggered` (motivo `BROWN-OUT` no log de boot):** a alimentação cai nos picos de corrente do rádio e na inicialização do Bluetooth. Foi visto com o cabo e a porta USB do notebook. Tente carregador de parede ou power bank, hub USB alimentado, cabo curto de qualidade e um capacitor de 100 a 470 µF entre 3V3 e GND perto do módulo. **Não desligue o detector de brown-out.** A opção `SEVENCHORD_BLE_TX_POWER` reduz a potência do rádio, mas seu efeito não foi comprovado.
- **O Windows não enxerga mais o SevenChord ou o monitor trava ao abrir a porta MIDI:** costuma ser um pareamento antigo; remova o dispositivo em Configurações > Bluetooth e dispositivos e pareie de novo.
