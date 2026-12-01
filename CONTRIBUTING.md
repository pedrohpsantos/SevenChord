# Como contribuir

O SevenChord é um projeto acadêmico (Fundamentos de Sistemas Embarcados, UnB/FCTE) mantido por um grupo de quatro pessoas.
As regras de colaboração e engenharia estão neste guia. A instalação e os comandos estão no [guia de desenvolvimento](DEVELOPMENT.md).

## Antes de começar

1. Instale o ESP-IDF **v5.5.6**, o PowerShell 7 e o gcc/clang do MSYS2 como em [`DEVELOPMENT.md`](DEVELOPMENT.md).
2. Rode `.\scripts\dev.ps1 check` (versões) e `.\scripts\dev.ps1 verify` (tudo que não precisa da placa). Os dois
   precisam passar **antes** de você mudar qualquer coisa: assim você sabe que um erro novo é seu.
3. Opcional, mas recomendado: `git config core.hooksPath .githooks` liga o hook que confere a formatação a cada commit.

## Fluxo de trabalho

- Trabalhe em uma branch própria (`feat/...`, `fix/...`, `docs/...`, `chore/...`) e abra um **merge request** para a `main`.
  Não faça push direto na `main` quando houver outra pessoa revisando.
- **Commits pequenos e atômicos**, no padrão [Conventional Commits](https://www.conventionalcommits.org/pt-br/) em
  português: `feat(core): ...`, `fix(buzzer): ...`, `docs: ...`, `test: ...`, `build: ...`, `chore: ...`. O assunto diz **o que**
  mudou; o corpo diz **por quê**.
- Commits feitos com ajuda de outras pessoas do grupo levam `Co-authored-by:` no fim da mensagem.
- Nunca versione `build*/`, `managed_components/`, `sdkconfig`, logs ou capturas. O que é perfil de configuração
  (`sdkconfig.defaults`, `.qemu`, `.bench`, `.hw`, `.cable`) é versionado; o `sdkconfig` gerado, não.
- O texto acadêmico do `README.md` (o estudo do Trabalho 2) só muda com decisão do grupo.

## Regras de engenharia

1. **Lógica sem hardware entra em `components/sevenchord_core` com teste de host primeiro.** Se for regra de segurança
   (por exemplo "nenhuma nota presa"), inclua um teste que falhe sem a regra.
2. O núcleo não inclui ESP-IDF, FreeRTOS, GPIO, ADC nem BLE. Interfaces pequenas, contratos documentados no cabeçalho.
3. Verifique todo `esp_err_t`; nunca engula erro. Em ISR: só `xTaskNotifyFromISR`/`xQueueSendFromISR`.
4. Valores de prioridade, pilha, fila e calibração só mudam **com medição**, registrada em `docs/engineering/`.
5. **Nunca invente uma medição.** O que não foi medido fica como "Não medido" nos documentos.
6. Nunca ative Secure Boot nem Flash Encryption, nunca grave eFuses, nunca desligue o detector de brown-out.

Antes de gravar em uma placa diferente, confira o chip e a flash com `dev.ps1 chip-info -Port COMx`. Faça capturas seriais com duração definida. O motor é o único escritor do estado musical. Mantenha as dependências de hardware fora do núcleo e confira os testes de ausência de notas presas antes de alterar filas ou transporte.

## O que precisa passar

| Verificação | Comando | Onde roda |
|---|---|---|
| Testes de host | `.\scripts\dev.ps1 test` | local e CI |
| Sanitizers (ASan + UBSan) | `.\scripts\dev.ps1 test-san` | local e CI |
| Cobertura do núcleo (≥ 98 % das linhas, ≥ 95 % dos ramos) | `.\scripts\dev.ps1 coverage` | local e CI |
| Formatação e análise estática (clang-format, clang-tidy, ruff) | `.\scripts\dev.ps1 lint` | local e CI |
| Testes das ferramentas Python | `.\scripts\dev.ps1 test-tools` | local e CI |
| Tudo acima de uma vez | `.\scripts\dev.ps1 verify` | local |
| Firmware padrão e perfis (0 avisos) | `.\scripts\dev.ps1 build`, `hw-build`, `bench-build`, `cable-build` | local e CI |
| Simulação QEMU (nenhuma nota presa, nenhum erro) | `.\scripts\dev.ps1 sim-build` e `sim` | local e CI |

`.\scripts\dev.ps1 format` corrige a formatação sozinho. Mudou o firmware? Rode também `all`, `sim-build` e `sim`.

## Revisão

- O MR descreve **o que mudou, por quê e como foi verificado** (use o modelo do GitLab). Diga também o que **não** foi verificado.
- Quem revisa confere: o teste novo falha sem a mudança, os números dos documentos vêm de medições, e nenhum arquivo
  gerado ou segredo entrou no diff.
- Mudança que altera pinagem, prioridades ou o formato das mensagens MIDI atualiza `docs/engineering/` no mesmo MR.

## Segurança

Veja [`SECURITY.md`](SECURITY.md). Nunca registre chaves, senhas ou tokens em commits, logs ou documentos.
