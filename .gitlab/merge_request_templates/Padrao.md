## O que mudou

<!-- Em uma ou duas frases. O assunto do commit diz o quê; aqui vale o porquê. -->

## Como foi verificado

- [ ] `.\scripts\dev.ps1 verify` passou (testes de host, sanitizers, cobertura, lint, testes das ferramentas)
- [ ] Mexeu no firmware: `.\scripts\dev.ps1 all`, `sim-build` e `sim` passaram, com 0 avisos
- [ ] Mexeu em lógica sem hardware: o teste novo **falha sem a mudança** e está em `components/sevenchord_core`
- [ ] Testado na placa (diga em qual perfil e o que foi observado)

## O que **não** foi verificado

<!-- Seja explícito: "não medi a latência", "não testei com o celular". Nunca preencha medição que não foi feita. -->

## Checklist de revisão

- [ ] Commits pequenos, em português, no padrão Conventional Commits
- [ ] Nenhum `build*/`, `sdkconfig`, log ou segredo no diff
- [ ] Documentos em `docs/engineering/` atualizados (pinagem, prioridades, mensagens MIDI, validação)
- [ ] Nenhuma ativação de Secure Boot, Flash Encryption ou gravação de eFuse; brown-out e watchdogs continuam ligados
