# Estado do projeto e o que sobra

**Projeto concluído em 2026-11-27 para o escopo combinado com o grupo:** o instrumento toca na bancada (teclas, direção do
joystick, palhetada, volume, buzzer e som no PC pelo cabo), o firmware compila sem avisos em todos os perfis, e o núcleo
tem testes de host, sanitizers, cobertura e análise estática, com CI configurado. A validação de ouvido foi feita pelo
usuário; o que não foi medido está dito como tal em [`bench-validation.md`](bench-validation.md).

## Atualização de 2026-12-01

O instrumento ganhou um perfil de alto-falante com síntese local de três vozes e um visor USB opcional. A placa iniciou com o servidor do visor desligado. A saída D33 comutou no teste de partida e o visor recebeu fundamental, terça e quinta juntas em uma tecla real. O registro de escuta e as medições estão na [validação de bancada](bench-validation.md). O [guia de uso](../../DEVELOPMENT.md#som-local-ao-ligar) descreve ligação, modos, volume e diagnóstico.

A entrega acadêmica tem critérios próprios. O [quadro de conformidade](trabalho-final.md) registra o estado de cada requisito, incluindo a aprovação da categoria B e o vídeo.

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
| Alto-falante do PC futuro | grupo | o teto de volume (`SEVENCHORD_VOLUME_MAX`, 112) é ajustável quando as peças chegarem |
| Minutos de CI do GitLab | quem administra o grupo da disciplina | todos os 11 jobs falharam em 2026-11-27 com "no more compute minutes available"; o pipeline foi restrito a merge requests, tags e execução manual. O `.gitlab-ci.yml` foi aceito (os 11 jobs foram criados) e os comandos foram validados localmente, mas o pipeline **nunca foi visto rodando** em um runner; a job `simulation` está como `allow_failure` até ser vista verde |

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
| Descrição do produto, fotos e diagramas (§3.1) | presentes; as 6 imagens referenciadas existem em `imagens/` |
| Características com fonte (§3.2) e tecnologias críticas | presentes, com referência por item |
| Proposta de reprodução com ESP32 (§3.3) | presente, e **implementada** neste repositório e **validada na bancada** (em parte por avaliação de ouvido) |
| 4 artigos sobre as tecnologias e 4 sobre a aplicação (§3.4) | presentes (A1–A4 e B1–B4), com resumo e link; nenhum PDF versionado |
| 5 produtos similares com tabela comparativa (§3.5) | presentes |
| Referências | as 45 referências do `README.md` têm definição e uso; nenhuma órfã |
| Arquivos em Markdown | sim; arquivo principal `README.md` |
| Licença do código | MIT (arquivo `LICENSE`); as dependências baixadas (`ble_midi`, `ble_conn_mgr`) são Apache-2.0 (ver `setup.md`) |
| Organização exigida (pasta com o nome do produto e merge request ao repositório da disciplina) | **a decidir com o grupo**: a data de entrega (03/11/2026) já passou e este repositório mantém o `README.md` na raiz. O `README.md` acadêmico não foi alterado |
| Commits e branches | histórico atômico, em português, com coautoria dos integrantes; `chore/setup-firmware` e `main` idênticas no remoto |
