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
| Entender o que está implementado e os parâmetros | [`docs/engineering/architecture.md`](docs/engineering/architecture.md) |
| Conferir a entrega do Trabalho Final e o roteiro de vídeo | [`docs/engineering/trabalho-final.md`](docs/engineering/trabalho-final.md) |
| Configurar áudio simultâneo em `D33` e amplificador do falante 8 Ω | [`docs/engineering/audio.md`](docs/engineering/audio.md) |
| Usar o Visor Web por USB ou Bluetooth | [`docs/engineering/site.md`](docs/engineering/site.md) |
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

## Som no PC sem Bluetooth e Visor Web ao vivo (USB + Bluetooth)
O firmware espelha cada mensagem MIDI na serial USB (`~M ...`) e publica quadros de estado (`~V1 ...`) tanto na USB quanto no serviço GATT BLE do Visor (`CONFIG_SEVENCHORD_LIVE_VIEW`, ligado por padrão fora do QEMU/bench).
- **Som no PC:** `.\scripts\dev.ps1 pc-synth-test` confere o som do PC (cria `build-tools\venv` com versões fixas) e `.\scripts\dev.ps1 pc-synth -Port COM3 -Seconds 600` toca o instrumento no sintetizador do Windows.
- **Visor Web ao vivo:** abra [`https://sevenchord-visor.vercel.app/`](https://sevenchord-visor.vercel.app/) no Chrome/Edge e clique em **Conectar USB** (desktop) ou **Conectar Bluetooth** (Android Chrome / PC com BLE compatível — não silencia o áudio local em `D33`), ou execute localmente `.\scripts\dev.ps1 live-view -Port COM3` e acesse `http://127.0.0.1:8765`. Nos modos **Acorde** e **Nota** exibe o teclado; no modo **Palhetada** alterna automaticamente para um **Violão de 6 cordas**.
- **Jingle *Noite Feliz*:** pode ser iniciado, parado ou colocado em **Repetir em loop** diretamente no site (por USB ou Bluetooth via `~J`/`~R`), ou segurando o botão do joystick por **3 segundos** e soltando; qualquer tecla interrompe imediatamente.

Não use `pc-synth` e `live-view` (nem o monitor serial) ao mesmo tempo na mesma porta COM. O passo a passo do que depende de uma pessoa está em `docs/engineering/checklist-usuario.md`.

## Qualidade e CI
`.\scripts\dev.ps1 verify` roda tudo que não precisa da placa: testes de host, testes com AddressSanitizer + UndefinedBehaviorSanitizer (clang), testes das ferramentas Python (pytest), `lint` (clang-format, clang-tidy no núcleo e ruff) e a cobertura do núcleo (falha abaixo de 98 % das linhas ou 95 % dos ramos). Rode também `node --test web/protocol.test.js` para validar o protocolo do visor web. Cada verificação também existe sozinha: `test`, `test-san`, `test-tools`, `lint`, `format-check`, `coverage`; `format` corrige a formatação. As ferramentas Python (inclusive o `clang-format`) ficam fixadas em `requirements-dev.txt` e são instaladas em `build-tools\venv`; o `clang-tidy` e o compilador clang dos sanitizers vêm do MSYS2 (`SEVENCHORD_CLANG_DIR`, padrão `C:\msys64\clang64\bin`).

O `.gitlab-ci.yml` roda os mesmos comandos no GitLab (somente em merge requests, tags e execução manual por falta de minutos de CI no grupo da turma) e `.github/workflows/ci.yml` executa automaticamente qualidade, testes de host/sanitizers/cobertura/Python/Web, compilação dos 6 perfis de firmware e simulação QEMU em cada push/PR no GitHub. `git config core.hooksPath .githooks` liga o hook que recusa commit com arquivo mal formatado. Regras de contribuição: `CONTRIBUTING.md`.

## Perfil alto-falante de 8 Ω (`profiles/sdkconfig.speaker`)
`.\scripts\dev.ps1 speaker-build` e `speaker-flash -Port COM3` compilam/gravam o firmware com `SEVENCHORD_SPEAKER_BOOST=y`, registro natural (`OCTAVE_SHIFT=0`) e volume até 127 no pino `D33` (mantendo BLE MIDI e Visor Web ligados). Veja o esquema de amplificador **PAM8403** em [`docs/engineering/audio.md`](docs/engineering/audio.md).

## Perfil só-cabo (`profiles/sdkconfig.cable`)
`.\scripts\dev.ps1 cable-build` e `cable-flash -Port COM3` geram o firmware sem Bluetooth (`profiles/sdkconfig.cable`, `build-cable\`), com a música local silenciada (ficam os bipes de estado). Toque pelo PC com `.\scripts\dev.ps1 pc-synth -Port COM3 -Seconds 600`. Para voltar ao firmware padrão com BLE: `.\scripts\dev.ps1 flash -Port COM3`.

## Perfil de hardware (`profiles/sdkconfig.hw`)
`.\scripts\dev.ps1 hw-build` e `hw-flash -Port COM3` geram o firmware real (teclas, joystick, áudio em D33) com o log de entrada ligado (`profiles/sdkconfig.hw`, `build-hw\`): eventos de teclas e o ADC do joystick a cada 200 ms. Para calibrar. Regrave a produção com `flash` ao terminar.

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
Confirme revisão e tamanho da Flash (a placa do projeto foi lida em 2026-11-19: ESP32-D0WD-V3 rev v3.1, 4 MB, o que `sdkconfig.defaults` já reflete). O firmware padrão é o instrumento completo (acordes simultâneos PDM em `D33`, BLE MIDI, serviço GATT do Visor Web e espelho serial; veja `docs/engineering/bench-validation.md` para o histórico de validação e pendências):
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
