# Próximos passos

O firmware do instrumento está implementado e verificado em PC e no simulador
(ver `setup.md`). O que resta depende da placa e dos componentes físicos e tem
procedimento e tabelas em `bench-validation.md`. Ordem por dependência.

**Sessão de bancada de 2026-11-26** (placa nua, Android com nRF Connect): boot, anúncio e
enlace BLE MIDI com o celular, fila e motor sob roteiro automático, pilhas e latência interna
foram medidos. **Não houve** teste de 30 min contínuos (resets por brown-out na alimentação USB do
notebook; maior trecho contínuo 15,1 min) e **não foi possível** o teste no PC. Os itens 1, 3, 4, 6
e 10 continuam **não medidos** por falta de componentes e instrumentos. Antes de repetir o item 7,
resolva a alimentação (carregador de parede ou power bank, hub alimentado, cabo curto, capacitor
de 100 a 470 µF entre 3V3 e GND).

| # | Item | Depende de | Critério de conclusão |
|---|---|---|---|
| 1 | Conferir as ligações (teclas, volume, botão do joystick, joystick, buzzer) | kit montado | tabela de ligações da §1 do roteiro preenchida; cada botão aparece no log com `SEVENCHORD_DIAG_INPUT_LOG` |
| 2 | Gravar o firmware padrão e conferir o boot | 1 | `instrument ready`, anúncio BLE e tom de "desconectado" no buzzer |
| 3 | Calibrar o joystick | 2 | parâmetros ajustados registrados na §2; as seis cordas disparam nos dois sentidos |
| 4 | Medir o ruído do ADC | 2 | tabela da §3 preenchida |
| 5 | Instrumento completo com o celular (nRF Connect e app sintetizador BLE-MIDI) | 2, 3 | acordes e palhetada soam no host, volume muda, bipes corretos |
| 6 | Medir a latência (GPIO de depuração + analisador) | 5 | tabela da §4 preenchida e comparada à meta de 30 ms; se não couber, ajustar filtro, intervalo de conexão e prioridades |
| 7 | Teste de 30 minutos sem nota presa, com desconexões (**não atingido**: brown-outs, ver acima) | 5 | tabela da §5; `overflow` = 0 |
| 8 | Ajustar prioridades, afinidade, pilhas e filas com a folga medida | 7 | tabela da §7 preenchida e `sc_config.h` atualizado |
| 9 | Outros hosts (PC, iOS/macOS), segurança e pareamento | 5 | comportamento por host registrado; decidir se há exigência de pareamento |
| 10 | Opcionais: sensor de impacto e MPU-6050 | componentes disponíveis | tabela da §9; o driver do MPU-6050 ainda **não foi validado** em hardware |
| 11 | Revisar o autoteste BLE e o log de diagnóstico | 9 | decidir se `SEVENCHORD_BLE_SELFTEST` continua no repositório |

## Decisões que dependem do grupo
- Abrir merge request no GitLab da turma e decidir como publicar o `main` (hoje só o branch `chore/setup-firmware` está no remoto).
- Modelo exato do IMU do kit (o código assume MPU-6050) e se o sensor de impacto existe.
- Manter ou remover o autoteste BLE depois da validação na bancada.

## Limitações conhecidas
- O QEMU da Espressif não emula Bluetooth, ADC nem LEDC; o simulador valida a lógica, as tarefas e o fluxo MIDI, não os periféricos.
- O `ble_midi` 0.1.0~2 é pré-1.0 e não registra o serviço GATT sozinho (o projeto o registra).
- Valores de calibração, prioridades, pilhas e filas são iniciais. As pilhas de `midi_tx`, `chord_engine`, `feedback` e `bench` tiveram a folga medida; `strum`, `scan_buttons` e `hit` não.
- Brown-outs na alimentação USB do notebook impediram o teste contínuo de 30 min.
- As ferramentas de PC em `tools/` (`ble_midi_monitor.py`, `win_midi_monitor.py`) não foram usadas com sucesso contra a placa; o Windows tinha um pareamento antigo do SevenChord.

## Revisão do `trabalho.md`
O `trabalho.md` descreve o Trabalho 2 (estudo e proposta). Conferido em 2026-11-26:

| Item | Situação |
|---|---|
| Nome completo e matrícula dos integrantes | presentes no `README.md` |
| Fotos e imagens | as 6 imagens referenciadas existem em `imagens/` |
| Referências | as 45 referências do `README.md` têm definição e uso; nenhuma órfã |
| PDFs de artigos no repositório | nenhum versionado (o trabalho proíbe) |
| Arquivos em Markdown | sim; arquivo principal `README.md` |
| Licença do projeto | **nenhuma definida**; o `trabalho.md` não exige. As dependências baixadas (`ble_midi`, `ble_conn_mgr`) são Apache-2.0 (ver `setup.md`). Se o código for publicado, o grupo precisa escolher uma |
| Organização exigida (pasta com o nome do produto e merge request ao repositório da disciplina) | **a confirmar com o grupo**: a data de entrega (03/11/2026) já passou e este repositório mantém o `README.md` na raiz. O `README.md` acadêmico não foi alterado |
| Commits e branches | histórico local atômico, em português, com coautoria dos quatro integrantes; o branch `chore/setup-firmware` ainda não foi integrado ao `main` remoto |
