# Ensaio de áudio na ESP32

Use o mesmo falante, resistor e perfil da apresentação. Feche o visor USB e outros monitores seriais. A imagem de ensaio toca automaticamente após cada reinício. Ao terminar, regrave o instrumento de uso normal.

O componente acrescenta os estímulos na fila de botões, após o debounce, e observa os blocos aceitos pelo driver I2S. O firmware continua usando o motor, a síntese, o volume, o D33 e o visor reais. A medição conta os bits em nível alto de cada amostra PWM, remove a média e calcula o RMS em janelas de 48.000 amostras. O resultado é o nível do sinal digital que chegou ao driver. Medir pressão sonora exige um microfone calibrado.

## Executar

No PowerShell com ESP-IDF 5.5.6 ativado, na raiz do projeto:

```powershell
idf.py -B build-audio-check -D SDKCONFIG=build-audio-check/sdkconfig -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/sdkconfig.local-audio;profiles/sdkconfig.speaker' -D EXTRA_COMPONENT_DIRS=tests/board/audio -p COM3 build flash
.\scripts\dev.ps1 log -Port COM3 -Seconds 85 -Reset -LogFile build-audio-check/captura.txt
python tests/board/audio/check.py build-audio-check/captura.txt
.\scripts\dev.ps1 speaker-flash -Port COM3
```

| Etapa no log | Estímulo e critério |
| --- | --- |
| `chord_max`, `chord_lower` | Segura Dó maior em 127 e depois de oito apertos em − (63). Devem aparecer três alturas no quadro USB e RMS inferior na segunda janela. |
| `note_lower`, `note_max` | Um clique curto seleciona Nota. O roteiro toca Dó5 em 63, aperta + oito vezes e repete em 127. Uma voz deve soar, com RMS maior na segunda janela. |
| `bells`, `silent_night` | Gera dois apertos de 3,2 s no centro, com pausa para cada frase terminar. Entre `start` e `end`, confira as alturas nos quadros `~V1`, a medição de sinal e o retorno ao repouso. |
| `rest` | Ao fim dos dois trechos, o RMS deve ser zero e as vozes devem estar inativas. |

A medida de cada jingle inclui as articulações do primeiro segundo. A porta USB também registra as mudanças de nota ao longo da frase. O ensaio de partida de 64 blocos deve ser repetido com o firmware de uso normal para medir o prazo sem a instrumentação de RMS.
