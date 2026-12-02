# Estado do projeto e o que sobra

> Para a conferência dos critérios do **Trabalho Final 2026/2 (Categoria B)**, foto da montagem e roteiro de vídeo, consulte [`trabalho-final.md`](trabalho-final.md). O visor web ao vivo está em [`web/`](../../web/) e publicado em [`https://sevenchord-visor.vercel.app/`](https://sevenchord-visor.vercel.app/).

**Projeto concluído em 2026-11-27 para o escopo combinado com o grupo (base musical restaurada em 2026-12-01 com visor web e jingles):** o instrumento toca na bancada (teclas, direção do
joystick, palhetada, volume, buzzer e som no PC pelo cabo), o firmware compila sem avisos em todos os perfis, e o núcleo
tem testes de host, sanitizers, cobertura e análise estática, com CI configurado. A validação de ouvido foi feita pelo
usuário; o que não foi medido está dito como tal em [`bench-validation.md`](bench-validation.md).

## Fora do escopo por decisão do grupo (2026-11-27)
Ficam registrados como **Não medido**, sem pendência:
- **Latência externa** (meta de 30 ms do trabalho): exige analisador lógico ou osciloscópio, que o grupo não tem. Existe a
  opção `SEVENCHORD_DEBUG_LATENCY_PIN` (GPIO 32) para quem tiver o instrumento; a latência **interna** medida foi ~3 ms.
- **Folga de pilha das tarefas com os eventos novos**: o grupo considerou desnecessária (nenhum reinício por estouro de
  pilha apareceu nos testes). Medir com `dev.ps1 hw-flash` e o log de diagnóstico se algum reinício inexplicado aparecer.
- **Som no celular por BLE MIDI**: o MIDI BLE Connect conecta e a placa envia o MIDI, mas não foi achado um app sintetizador
  que o receba. O caminho do PC pelo cabo cobre o uso.
- **Opcionais** (sensor de impacto e MPU-6050): componentes ausentes; continuam desligados por padrão.

## Pendências de pessoas
| Item | Quem | Situação |
|---|---|---|
| Teste de 30 minutos contínuos, sem brown-out | usuário (2026-11-28) | alimentar a placa por carregador de parede ou power bank com cabo curto; `.\scripts\dev.ps1 log -Port COM3 -Seconds 1900 -Reset -LogFile teste30.log`; registrar a duração exata |
| Branch padrão `main` no GitLab | Maintainer do projeto | a conta do usuário não tem permissão; `main` e `chore/setup-firmware` estão idênticas |
| Alto-falante de 8 Ω no `D33` | grupo | perfil `profiles/sdkconfig.speaker` (`dev.ps1 speaker-flash`) já pronto; ligar via amplificador **PAM8403** + filtro RC (`1 kΩ` + `10 nF`) e capacitor de acoplamento `1–10 µF` (ver [`audio.md`](audio.md)) |
| Validação de ouvido dos acordes simultâneos PDM em `D33` e Web Bluetooth no celular | usuário | conferir acordes simultâneos no buzzer/speaker após `dev.ps1 flash` e abrir [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/) via **Conectar Bluetooth** no Android Chrome |
| Vídeo final (≤ 15 min) e proteção de branch no GitHub | grupo / dono do repo | seguir o roteiro em [`trabalho-final.md`](trabalho-final.md) e habilitar *Branch protection* na `main` do GitHub exigindo o check `CI` |
| Minutos de CI do GitLab | quem administra o grupo da disciplina | os 11 jobs falharam em 2026-11-27 por falta de minutos; o espelho no GitHub (`.github/workflows/ci.yml`) executa automaticamente qualidade, testes, cobertura, testes do visor, todos os 6 perfis de firmware e simulação QEMU |

## Limitações conhecidas
- O QEMU da Espressif não emula Bluetooth, ADC nem LEDC; o simulador valida a lógica, as tarefas e o fluxo MIDI, não os periféricos.
- O `ble_midi` 0.1.0~2 é pré-1.0 e não registra o serviço GATT sozinho (o projeto o registra).
- Valores de calibração, prioridades, pilhas e filas são iniciais, ajustados só pelo que foi medido (centro dos eixos do joystick).
- Brown-outs na alimentação USB do notebook impediram o teste contínuo de 30 min; o perfil só-cabo desliga o rádio e pode ajudar (hipótese, não testada).
- O enlace BLE MIDI não exige pareamento (ver `SECURITY.md`).
- O Bluetooth do PC de desenvolvimento (MediaTek MT7921) não completou a conexão com a placa; o celular conecta.
- O clique longo do botão do joystick (700 ms) para entrar na palhetada foi escolha do desenvolvimento.

## Revisão do `trabalho.md`
O `trabalho.md` descreve o Trabalho 2 (estudo e proposta). Conferido em 2026-11-27:

| Item | Situação |
|---|---|
| Nome completo e matrícula dos integrantes | presentes no `README.md` |
| Descrição do produto, fotos e diagramas (§3.1) | presentes; as 6 imagens referenciadas existem em `docs/imagens/` |
| Características com fonte (§3.2) e tecnologias críticas | presentes, com referência por item |
| Proposta de reprodução com ESP32 (§3.3) | presente, e **implementada** neste repositório e **validada na bancada** (em parte por avaliação de ouvido) |
| 4 artigos sobre as tecnologias e 4 sobre a aplicação (§3.4) | presentes (A1–A4 e B1–B4), com resumo e link; nenhum PDF versionado |
| 5 produtos similares com tabela comparativa (§3.5) | presentes |
| Referências | as 45 referências do `README.md` têm definição e uso; nenhuma órfã |
| Arquivos em Markdown | sim; arquivo principal `README.md` |
| Licença do código | MIT (arquivo `LICENSE`); as dependências baixadas (`ble_midi`, `ble_conn_mgr`) são Apache-2.0 (ver `setup.md`) |
| Organização exigida (pasta com o nome do produto e merge request ao repositório da disciplina) | **a decidir com o grupo**: a data de entrega (03/11/2026) já passou e este repositório mantém o `README.md` na raiz. O `README.md` acadêmico não foi alterado |
| Commits e branches | histórico atômico, em português, com coautoria dos integrantes; `chore/setup-firmware` e `main` idênticas no remoto |
