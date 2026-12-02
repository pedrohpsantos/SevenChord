# Licenças e Componentes de Terceiros

O código autoral do SevenChord é distribuído sob a licença **[MIT](LICENSE)**. Abaixo estão as dependências e mídias de terceiros utilizadas pelo projeto:

## Componentes de firmware (ESP-IDF Component Manager)

| Componente | Versão fixada | Licença | Origem |
| --- | --- | --- | --- |
| ESP-IDF | `v5.5.6` | Apache-2.0 | Espressif Systems |
| `espressif/ble_midi` | `0.1.0~2` | Apache-2.0 | `main/idf_component.yml` / `dependencies.lock` |
| `espressif/ble_conn_mgr` | `1.3.6` (via `dependencies.lock`) | Apache-2.0 | Espressif Systems |

## Ferramentas de desenvolvimento e testes (`requirements-dev.txt`)

| Pacote | Finalidade | Licença |
| --- | --- | --- |
| `clang-format` | Formatação C11 | Apache-2.0 with LLVM Exception |
| `clang-tidy` (`23.1.4` no CI) | Análise estática C11 | Apache-2.0 with LLVM Exception |
| `ruff` | Lint e formatação Python | MIT |
| `pytest` | Testes das ferramentas Python | MIT |
| `gcovr` | Relatório de cobertura do núcleo | BSD-3-Clause |
| `pyserial` / `winrt-*` (opcionais em `dev.ps1`) | Ponte serial e sintetizador MIDI no Windows | BSD-3-Clause / MIT |

## Imagens de referência acadêmica

As 6 imagens em [`docs/imagens/`](docs/imagens/) pertencem à **© InstaChord Inc.** e são usadas exclusivamente com finalidade acadêmica e atribuição explícita no estudo técnico do [`README.md`](README.md) (Trabalho 2 · UnB/FCTE).
