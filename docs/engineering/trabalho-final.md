# Trabalho final 2026/2 · SevenChord

**Parecer técnico.** O instrumento reproduz parte do InstaChord+ IC-31 com processamento musical embarcado. Enquadra-se tecnicamente na **categoria B**. O grupo informou em 01/12/2026 que o professor aceitou a categoria B. O [registro do ensaio no Android](evidencias/android-reconexao.txt) documenta, pelo lado da placa, Dó com enlace ativo, Ré durante a queda e Mi depois da nova assinatura. O [vídeo técnico legendado (1 min 14 s)](evidencias/demonstracao.webm) apresenta a montagem, a execução medida e os ensaios de falha. O firmware de uso diário prioriza o áudio local. Para apresentar comunicação sem fio e áudio local na mesma imagem, existe um perfil de demonstração.

## Matriz de escopo e evidência

| Critério do enunciado | Implementação e contribuição do grupo | Estado da evidência |
| --- | --- | --- |
| Reprodução parcial do produto (1,0) | Sete teclas escolhem a fundamental. O joystick escolhe qualidade/acidente, alterna nota/acorde e dispara palhetadas. O motor converte gestos em alturas e gerencia a duração de cada voz. O visor USB substitui a visualização integrada. | Modos e controles exercitados em bancada. Acordes locais verificados por espectro e quadros seriais. |
| Entradas e saídas (1,5) | Teclas e joystick analógico de dois eixos → classificação do gesto → falante ou buzzer no D33. Uma fonte física e uma saída bastam na trilha B. Eixos e teclas são interfaces. IMU e impacto são opcionais. | Integração física parcial documentada. Categoria B aceita pelo professor, conforme confirmação do grupo em 01/12/2026. |
| Profundidade (3,0) | Modalidade de interação em tempo real. Filtragem, histerese e rearme de palhetada, máquina de modos, três osciladores, envelope, renderização em blocos e controle de picos. Na tecla Dó, troca maior/menor desloca somente a terça. | Núcleo próprio em C, testes de espectro e de energia sobre a saída digital. O timbre acústico depende do transdutor. |
| Robustez (1,5) | Timeout evita nota presa quando se perde uma soltura. A fila preserva finalizações de notas sob congestionamento. O receptor é ressincronizado após reconexão. | Ensaios independentes de timeout, fila saturada e enlace em `test_engine.c`, `test_midi.c` e QEMU. Seis cenários abaixo. |
| ESP-IDF e FreeRTOS (1,5) | DevKit V1, ESP32-D0WD-V3, ESP-IDF 5.5.6, C11, FreeRTOS SMP e NimBLE. Dependência BLE MIDI 0.1.0~2 fixada. ISR notifica o scanner. O motor é o único escritor do estado musical. | Código, configuração e builds. Tabela de tarefas, prioridades e primitivas na [arquitetura](architecture.md). Reprodução no [guia de desenvolvimento](../../DEVELOPMENT.md). |
| Comunicação sem fio (1,0) | Bluetooth LE transporta eventos musicais. O firmware local e a página USB funcionam independentemente do rádio. No perfil BLE, o TX usa uma tarefa separada. Na perda de enlace o motor encerra as notas antigas e aceita novas teclas. Escritas MIDI recebidas passam ao parser, sem comando remoto para acionar o falante. | Tráfego real do Android e interrupções na [bancada](bench-validation.md). Retomada exercitada no simulador. Na montagem atual, o perfil combinado iniciou e o Windows descobriu SevenChord em duas buscas. As duas tentativas de assinatura foram limitadas a 25 s e terminaram sem notificações verificadas. No ensaio posterior com o Android, a placa registrou ambas as assinaturas e as teclas antes, durante e depois da queda. A gravação ou o log do celular complementa a evidência de recepção. Wi-Fi, MQTT e RPC são opcionais nesta escolha. |
| Documentação e vídeo (0,5) | Foto real, pinagem, matriz, arquitetura, medidas, reprodução e roteiro abaixo. | O vídeo técnico reproduz dados reais, com legendas sobre a origem de cada ensaio. Resta complementar com a filmagem da execução manual e do enlace na montagem final. |

## Montagem e reprodução

![ESP32 DevKit na protoboard com teclas e buzzer à época da foto](evidencias/montagem-devkit.jpg)

A montagem atual usa o buzzer passivo no D33 e GND. O perfil dedicado combina o timbre de piano, três notas simultâneas e comunicação BLE. A foto mostra a montagem com buzzer. Para o ensaio do falante, a rota prevista é D33 → resistor de 470 Ω em série → falante de 8 Ω / 0,5 W → GND. O valor instalado deve ser conferido na montagem. Alimente a ESP32 pelo USB e o joystick em 3,3 V. O [mapa da placa](hardware-assumptions.md) detalha pinos, alimentação e opcionais.

```text
Teclas C D E F G A B  → GPIO 13 14 4 16 17 18 19 → scanner → fila de botões
Volume −/+ e clique   → GPIO 23/27 e 25          → scanner → fila de botões
Joystick X/Y          → ADC1 GPIO 34/35          → filtro → fila de gestos
Filas → motor musical → estado mais recente → misturador → DMA/I2S → D33 → buzzer ou falante conforme o perfil
                     ├→ visor USB opcional
                     └→ fila de mensagens → BLE MIDI no perfil de demonstração
```

No ambiente ESP-IDF ativado, o comando abaixo compila a imagem para a apresentação. Use um diretório de build próprio. Gravar essa imagem permite demonstrar BLE. Para retomar o uso diário, grave o perfil do falante descrito no guia.

```powershell
idf.py -B build-wireless-demo -D SDKCONFIG=build-wireless-demo/sdkconfig -D 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/sdkconfig.local-audio;profiles/sdkconfig.speaker;profiles/sdkconfig.wireless-demo' build
idf.py -B build-wireless-demo -p COM3 flash
```

O produtor entrega blocos de 96 amostras a 48 kHz, com prazo de 2 ms e três descritores DMA (6 ms nominais). A fila de áudio guarda o estado mais recente. A tarefa de áudio possui 4096 bytes de pilha, prioridade 5 e um buffer de 768 bytes para o bloco PWM. Uma escrita curta ou vencida é registrada e a tarefa tenta de novo. O DMA limpa buffers usados. O visor, prioridade 1, lê cópias a cada 20 ms e publica também um sinal de vida. Os jingles usam o relógio do motor, sem criar novas tarefas ou bloquear o teclado.

## Ensaios reproduzíveis

Rode `scripts/dev.ps1 verify` no PowerShell e, para o cenário de enlace, `sim-build` e `sim`. Os arquivos citados estão em [tests/host](../../tests/host/) e [tests/tools](../../tests/tools/). A [validação física](bench-validation.md) preserva as condições das sessões anteriores.

| Caso e entrada | Procedimento e resultado esperado | Observação e evidência |
| --- | --- | --- |
| 1 · Acorde maior e menor | Segurar Dó, depois mover o joystick para baixo. Três frequências simultâneas. A terça desce um semitom. | `test_tone` encontra as três frequências na mesma janela. Bancada registrou três vozes simultâneas para Dó maior. |
| 2 · Nota individual | Alternar por clique curto e segurar Dó. Soltar para silenciar. | Motor e síntese verificam uma voz, envelope e retorno ao silêncio. Sete teclas apareceram individualmente no visor em bancada. |
| 3 · Limite de volume | Repetir + no teto e − no piso. O motor satura nos limites configurados. | `test_volume_min_max_limits` e testes do ganho. Botões e bipes aprovados anteriormente pelo usuário. |
| 4 · Falha de entrada | Injetar pressão sem evento de soltura e avançar o relógio além do timeout. | `test_engine` verifica o encerramento da nota travada. Em outro teste, `test_hysteresis_under_oscillation` cobre ruído próximo da fronteira do joystick. |
| 5 · Perda e retomada | Derrubar o enlace com notas ativas, reconectar e tocar outra tecla. Esperam-se limpeza, CC 123 e novas notas. | Roteiro QEMU e teste de flutuação do enlace. Android recebeu notificações reais em bancada. Na montagem final com perfil combinado, a captura serial mostra a execução de Ré durante a queda e Mi depois da segunda assinatura. |
| 6 · Sobrecarga e reinício | Saturar fila, emitir solturas e deixar a fila drenar. Reiniciar a placa. Esperam-se zero notas presas e nova inicialização. | Testes de congestionamento e de 300.000 eventos com contador de tempo circular. Há registro físico de boot e brown-outs na sessão BLE. |
| 7 · Melodias opcionais | Segurar o centro por 3 s e soltar. Repetir para a segunda melodia. Pressionar uma tecla para retomar a execução manual. | `test_jingle` verifica notas, pausas, limites e fim de ambos os trechos. Os dois trechos foram acionados e concluídos na placa por eventos injetados, com as alturas verificadas e retorno ao silêncio. A avaliação de ouvido e o cancelamento por tecla física seguem pendentes. |

## Métricas e evidências

1. **Função principal.** Meta definida antes da mudança de timbre: RMS superior a 26 passos PWM para Dó5 e a 19 para sua tríade no volume 127. O mesmo teste exigiu presença das três frequências do acorde. Uma janela determinística de 48.000 amostras por estímulo, após descarte de 1.024 amostras. A referência falhou nas duas metas. Valores antes/depois: 23,723/28,690 (nota) e 17,516/20,272 (acorde). O resultado mede a componente alternada digital. Potência na bobina, pressão sonora e distorção acústica: Não medido (instrumento/componente ausente na bancada).
2. **Robustez.** Meta do teste de tempestade: zero notas presas e zero solturas órfãs. Uma sequência reprodutível de 300.000 eventos, semente `0x12345678`, com comparação entre motor e modelo do receptor a cada evento. O teste passou. O QEMU realiza um ensaio independente de queda de enlace com o firmware. A mesma semente reproduz a mesma trajetória.
3. **Prazo físico.** O firmware cronometra 64 blocos durante o acorde de partida. Meta de síntese por bloco inferior a 2.000 µs. Inclui interrupções e exclui espera pelo DMA. O log `boot render` registra média, máximo e total fora do prazo. Repetir três boots na mesma alimentação. A duração de um bloco não mede latência ponta a ponta. Ver resultados efetivamente coletados na [bancada](bench-validation.md).

A [saída dos testes e do simulador](evidencias/audio-host-qemu.txt) acompanha estes resultados. Na placa, em três partidas, 192 de 192 blocos terminaram antes de 2 ms. O máximo foi 306 µs. A [captura física](evidencias/audio-esp32.txt) também registra volume, alturas e o retorno ao silêncio após os jingles.

## Ensaio Android com nRF Connect for Mobile

Use o perfil do buzzer com BLE (`./scripts/dev.ps1 buzzer-flash -Port COM3`) ou o perfil combinado do falante. Mantenha a placa ligada durante todo o ensaio. A segunda pessoa pode filmar a tela do Android, a mão nas teclas e o som do instrumento em uma tomada contínua de aproximadamente 90 segundos. Com apenas um celular, use a gravação de tela com o microfone habilitado e identifique em voz alta a tecla tocada. Conserve o log do app como evidência complementar.

1. Abra **Scanner → Scan**. Permita acesso a dispositivos próximos se solicitado. Em **SevenChord**, toque **Connect**.
2. Na aba do dispositivo, expanda o serviço MIDI `03b80e5a-ede8-4b33-a751-6ce34ec4c700`. Em algumas versões aparece como *Unknown Service*. Na característica `7772e5db-3868-4112-a1a9-f2669d106bf3`, ative **Notify / Enable notifications**. O ícone ou o menu fica na linha da característica. Confira o registro de ativação das notificações.
3. Com o joystick centrado, pressione Dó por um segundo e solte. Mostre o falante tocando e os novos registros **Notification received** no Android ao apertar e ao soltar. O firmware pode enviar várias notas em um mesmo pacote.
4. Toque **Disconnect** no app. Mostre **Disconnected**. Solte qualquer tecla anterior e toque uma nova, por exemplo Ré. Filme o som local e a ausência de novas notificações durante a desconexão. Uma ligação restabelecida automaticamente invalida essa parte da tomada.
5. Volte ao scanner, conecte novamente a **SevenChord** e confira que **Notify** está ativo na mesma característica. Toque e solte Mi. Mostre os novos horários das notificações e o som local. O primeiro pacote após habilitar notificações pode conter mensagens de sincronização. As notificações geradas pelo seu toque são a evidência da retomada.
6. Salve a gravação e, se disponível, exporte ou compartilhe o log da aba do dispositivo. Para o relatório, identifique a primeira conexão, a queda e a segunda conexão, com uma tecla demonstrada de cada lado. Registre eventuais resets separadamente.

O celular atua como monitor de mensagens MIDI. O som para esta demonstração vem do buzzer ou falante conectado à ESP32. No primeiro ensaio combinado, o grupo relatou que não ouviu o falante e optou pelo buzzer. Use teclas manuais para a prova do enlace, pois as melodias de dezembro tocam no motor de áudio local. [Documentação do nRF Connect para Android](https://github.com/nordicsemi/Android-nRF-Connect).

## Roteiro para a filmagem do grupo · 10 a 12 minutos

1. **0–2 min.** Identificar a DevKit, joystick, teclas, resistor, falante e a foto. Alimentar a placa, manter o visor fechado e tocar.
2. **2–5 min.** Demonstrar os casos 1 a 3 com o visor. Mostrar a terça mudando, o modo Nota, volume e palhetada.
3. **5–7 min.** Demonstrar um jingle e interrompê-lo com uma tecla. Exibir a janela de espectro ou as saídas dos testes e comparar o RMS com a referência.
4. **7–10 min.** Com o perfil combinado, usar o Android para receber notas, desconectar, tocar localmente, reconectar e enviar novas notas. Registrar o comportamento real e eventual reset.
5. **10–12 min.** Mostrar o encerramento da nota sem soltura, a tempestade simulada, o prazo dos blocos e as limitações. Anexar o vídeo da demonstração ao índice do projeto quando disponível.
