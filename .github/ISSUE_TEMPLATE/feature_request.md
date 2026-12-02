---
name: Proposta de melhoria
about: Sugerir recurso novo no firmware, visor web, áudio ou documentação
title: "feat: "
labels: ["enhancement"]
---

## Motivação
Qual problema ou melhoria de uso/nota esta mudança resolve?

## Proposta técnica
- Núcleo (`components/sevenchord_core/`): precisa de teste de host antes do driver?
- Firmware (`main/`): altera pinagem, tarefas, prioridades ou filas?
- Visor web (`web/`): impacto em USB / Bluetooth / acessibilidade?

## Critérios de aceitação
- [ ] Testes de host e cobertura (>= 98 % linhas / >= 95 % ramos)
- [ ] Compilação sem avisos (`dev.ps1 build` e perfis afetados)
- [ ] Simulação QEMU passando (`dev.ps1 sim`)
- [ ] Documentação atualizada em `docs/engineering/`
