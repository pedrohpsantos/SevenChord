---
name: Relato de bug
about: Reportar falha no firmware, visor web, áudio ou ferramentas
title: "fix: "
labels: ["bug"]
---

## O que aconteceu
Descreva o comportamento observado de forma objetiva.

## Comportamento esperado
Descreva o que deveria ter acontecido.

## Como reproduzir
1. Perfil gravado (`default`, `speaker`, `cable`, `hw`, `bench`, `qemu`):
2. Passos exatos:
3. Navegador / SO (se envolver o visor web ou BLE):

## Evidências
- Hash do commit (`git rev-parse --short HEAD`):
- Log serial capturado com limite de tempo (`.\scripts\dev.ps1 log -Port COM3 -Seconds 30`):
- Saída de `.\scripts\dev.ps1 verify` (se aplicável):
