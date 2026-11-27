# Segurança

O SevenChord é um projeto acadêmico: um instrumento musical em ESP32 que fala BLE MIDI e, opcionalmente, MIDI pela serial
USB. Ele **não** guarda dados de pessoas, não tem rede Wi-Fi e não é mantido como produto.

## Reportar um problema

Abra uma *issue* **confidencial** no GitLab do projeto, descrevendo o que você observou, em qual versão (hash do commit) e
como reproduzir. Não publique detalhes de uma falha antes de o grupo responder.

## Decisões de segurança do projeto

- **Secure Boot e Flash Encryption ficam desligados de propósito**: eles gravam eFuses de forma irreversível e a placa de
  desenvolvimento é compartilhada. O detector de brown-out e os watchdogs ficam **ligados**.
- O enlace BLE MIDI **não exige pareamento**: qualquer dispositivo próximo pode se conectar e tocar notas. Isso é aceitável
  para um instrumento de bancada; uma versão para uso real precisaria de pareamento com ligação segura (LE Secure Connections).
- O espelho serial (`~M ...`) expõe pela USB só mensagens MIDI.
- Dependências externas: `espressif/ble_midi` (pré-1.0, versão fixada em `main/idf_component.yml` e `dependencies.lock`) e
  as ferramentas Python fixadas em `requirements-dev.txt`. Atualizar qualquer uma é um commit deliberado.

## O que nunca deve entrar no repositório

Chaves, senhas, tokens, arquivos `sdkconfig` gerados e logs de captura da placa. Se algo assim for publicado por engano,
trate como comprometido, revogue e avise o grupo.
