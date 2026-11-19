# Guia de desenvolvimento

Comandos para **PowerShell 7 no Windows 11**, o ambiente em que o setup foi
executado. Versões usadas estão registradas em
[`docs/engineering/setup.md`](docs/engineering/setup.md).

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

## Gravar e monitorar (NÃO executado no setup)
Nenhuma placa estava conectada durante o setup. Antes de gravar, confirme que a placa é uma ESP32 clássica (ESP32-WROOM-32) e descubra a porta:
```powershell
[System.IO.Ports.SerialPort]::GetPortNames()
```
Então, substituindo `COMx`:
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
- **Porta COM não aparece:** instale o driver do conversor USB-UART da placa (CP210x ou CH340, a confirmar na placa) e use cabo USB **de dados**.
- **Falha ao baixar componentes:** verifique a rede/proxy e rode `idf.py reconfigure` de novo.
- **Compilador do host não encontrado:** ajuste o caminho do `-DCMAKE_C_COMPILER` ou instale um compilador C (por exemplo MSYS2 mingw-w64).
