# Suporte e Diagnóstico

O SevenChord é um projeto acadêmico de código aberto (licença MIT). Antes de abrir uma *issue*, consulte os guias abaixo:

- **Instalação e compilação (ESP-IDF v5.5.6, PowerShell 7, driver CP2102):** [`DEVELOPMENT.md`](DEVELOPMENT.md)
- **Pinagem física e alimentação 3,3 V / brown-out:** [`docs/engineering/hardware-assumptions.md`](docs/engineering/hardware-assumptions.md)
- **Áudio simultâneo em D33 (buzzer passivo e alto-falante `8 Ω / 0,5 W` + PAM8403):** [`docs/engineering/audio.md`](docs/engineering/audio.md)
- **Visor Web ao vivo (USB Web Serial + Web Bluetooth):** [`docs/engineering/site.md`](docs/engineering/site.md)
- **Resultados e roteiro de bancada:** [`docs/engineering/bench-validation.md`](docs/engineering/bench-validation.md)

## Problemas mais frequentes

1. **Porta COM não aparece no Windows:** instale o driver Silicon Labs CP210x e use cabo USB **de dados** (`.\scripts\dev.ps1 ports`).
2. **Placa reinicia com `BROWN-OUT` ao usar BLE:** a porta USB do notebook pode não suportar picos de corrente do rádio; alimente por carregador 5 V / 2 A, power bank ou hub USB alimentado e mantenha o detector de brown-out ligado.
3. **Web Bluetooth no Windows:** adaptadores como MediaTek MT7921 podem falhar ao conectar com a ESP32; use **Conectar Bluetooth** no Chrome para Android (ou outro adaptador BLE) ou **Conectar USB** no Chrome/Edge do desktop.
4. **Falhas de segurança:** siga [`SECURITY.md`](SECURITY.md).
