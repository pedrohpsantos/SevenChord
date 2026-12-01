# Guia do instrumento

| Quero… | Comece por aqui |
| --- | --- |
| Usar buzzer ou falante, alternar nota e acorde ou escolher um jingle | [Som local e controles](../../DEVELOPMENT.md#som-local-ao-ligar) |
| Ver as notas que a placa está tocando | [Visor público](https://sevenchord-visor.vercel.app/) · [conexão USB](../../DEVELOPMENT.md#visor-ao-vivo) |
| Identificar pinos e conferir a montagem | [Mapa de GPIO](hardware-assumptions.md) · [foto da protoboard com buzzer](evidencias/montagem-devkit.jpg) |
| Instalar as ferramentas ou gravar outra placa | [Guia de desenvolvimento](../../DEVELOPMENT.md) · [histórico do setup](setup.md) |
| Entender o firmware e seus limites | [Arquitetura, tarefas e algoritmo](architecture.md) |
| Repetir a medição de volume e os jingles na placa | [Ensaio de áudio na ESP32](../../tests/board/audio/README.md) |
| Consultar medições e evidências | [Histórico de bancada](bench-validation.md) · [captura da ESP32](evidencias/audio-esp32.txt) · [saída dos testes de host e QEMU](evidencias/audio-host-qemu.txt) |
| Preparar a apresentação | [Critérios do trabalho, matriz e roteiro de vídeo](trabalho-final.md) · [pendências](next-steps.md) |

## Onde alterar o projeto

| Diretório | Responsabilidade |
| --- | --- |
| [components/sevenchord_core](../../components/sevenchord_core/) | Regras musicais, síntese, articulação, tratamento de gestos e filas, testáveis em PC. |
| [main](../../main/) | Aplicação ESP-IDF, entradas físicas, tarefas, áudio no D33 e comunicação. |
| [tests/host](../../tests/host/), [tests/tools](../../tests/tools/) e [tests/board](../../tests/board/) | Testes da lógica em C, ferramentas Python e ensaios que exigem a ESP32 física. |
| [web](../../web/) e [tools](../../tools/) | Visor estático, ponte USB local, captura serial e utilitários de verificação. |
| [scripts](../../scripts/) | Comandos PowerShell para desenvolver, testar e gravar. |
| [evidencias](evidencias/) | Foto da montagem e saídas selecionadas de ensaios identificados pela origem. |

O ESP-IDF lê a base `sdkconfig.defaults` na raiz. As variações ficam em [profiles](../../profiles/). Para o buzzer passivo com Bluetooth, use `./scripts/dev.ps1 buzzer-flash -Port COM3`. Para o instrumento com o falante, use `./scripts/dev.ps1 speaker-build` ou `./scripts/dev.ps1 speaker-flash -Port COM3`. O perfil combinado de áudio e rádio para a apresentação está descrito no [relatório acadêmico](trabalho-final.md).
