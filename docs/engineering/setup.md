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
| Portas seriais | nenhuma detectada |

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
| `idf.py build` com pinagem, Flash 4 MB e `app_main` chamando `esp_ble_midi_profile_init/deinit` | PASS, 0 avisos; `sevenchord.bin` 0x2e190 bytes |
| `CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y` / `CONFIG_ESPTOOLPY_FLASHSIZE="4MB"` no `sdkconfig` gerado | PASS (provisório) |
| `esp_ble_midi_profile_init` e `esp_ble_midi_profile_deinit` presentes no `build/sevenchord.elf` (`nm`) | PASS |
| Detecção de porta serial (`SerialPort.GetPortNames`, `Win32_PnPEntity`) | nenhuma porta: placa não conectada |

### Alcance da validação BLE
Provado: o componente foi resolvido, entrou no grafo de compilação, foi
compilado, o cabeçalho público é encontrado pelo `main` (via `REQUIRES`) e,
como `app_main` chama `esp_ble_midi_profile_init/deinit`, esses símbolos estão
**ligados no executável** (`nm` no `.elf`).
**Não provado (exige a placa e um celular ou PC):** início da pilha NimBLE,
anúncio, pareamento, envio de notas e latência. O smoke test não inicia a
pilha BLE.

### Achado: o `ble_midi` 0.1.0~2 não registra o serviço GATT sozinho
O README do componente cita `esp_ble_midi_svc_init()`/`esp_ble_midi_svc_deinit()`,
mas essas funções **não existem** no cabeçalho nem no código da versão 0.1.0~2
baixada (verificado por `grep`). `esp_ble_midi_profile_init()` apenas cria o
mutex e o estado interno. Como o exemplo oficial (branch `master`) usa
`svc_init`, a versão publicada diverge do README e do exemplo.
Consequência: para anunciar o serviço BLE-MIDI, o serviço GATT precisa ser
registrado pela aplicação via `esp_ble_conn_add_svc()` do `ble_conn_mgr`, com
os UUIDs de `esp_ble_midi.h`. Isso equivale a definir o serviço GATT no
projeto, o que o escopo do setup pedia para **não** fazer automaticamente.
Nada foi anunciado nem registrado; a decisão está pendente (ver `next-steps.md`).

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

## Hardware (do setup)
A placa foi confirmada por inspeção visual (ESP32 DevKit V1, 30 pinos,
ESP-WROOM-32, target `esp32`); detalhes e pinagem em `hardware-assumptions.md`.
O mapa de GPIO está em `main/sevenchord_pins.h` e a Flash de 4 MB em
`sdkconfig.defaults` é provisória.

## Bloqueado até a placa ser conectada
Executar, nesta ordem, quando a placa estiver na USB (PowerShell, após `export.ps1`):
```powershell
[System.IO.Ports.SerialPort]::GetPortNames()
Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match 'COM\d' } | Select-Object Name,DeviceID
esptool.py -p COMx chip_id
esptool.py -p COMx flash_id
```
Registrar revisão do chip, tamanho da Flash e VID/PID da ponte USB-UART em
`hardware-assumptions.md`, ajustar `CONFIG_ESPTOOLPY_FLASHSIZE_*` se o tamanho
não for 4 MB e só então executar `idf.py -p COMx flash monitor`. Esses
comandos são somente leitura (exceto o `flash` final) e **não** foram
executados.

## Não executado
- Gravação em placa, `erase-flash`, eFuses, Secure Boot e Flash Encryption.
- Pareamento, envio de notas BLE MIDI e medição de latência.
- Merge request e publicação do `main` no remoto. O branch `chore/setup-firmware` foi enviado ao `origin`.
