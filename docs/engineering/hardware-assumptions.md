# Hardware: confirmado e pendente

Fontes do que está "confirmado": inspeção visual da placa feita pelo grupo e
leituras feitas com a placa conectada em 2026-11-19 (`esptool chip_id` e
`flash_id`, porta COM3). O MAC do chip foi lido mas não é registrado aqui.

## Confirmado (inspeção visual)
| Tema | Valor |
|---|---|
| Placa | ESP32 DevKit V1 (layout DOIT, 30 pinos), versão com conector USB-C, botões físicos EN (reset) e BOOT (GPIO0) |
| Módulo | ESP-WROOM-32 genérico ("ESP-32 / WiFi+BT SoC Inside / ISM 2.4G 802.11/b/g/n") |
| Target | `esp32` (ESP32 clássico; não é S2, S3 nem C3) |
| Ponte USB-UART (U2) | **CP2102** (Windows listou "CP2102 USB to UART Bridge Controller", VID 10C4, PID EA60, quando a placa foi conectada em 2026-11-19) |

### Pinagem física dos 30 pinos (do topo/antena para a base/USB-C)
- Lado esquerdo (15): EN, VP (GPIO36), VN (GPIO39), D34, D35, D32, D33, D25, D26, D27, D14, D12, D13, GND, VIN.
- Lado direito (15): D23, D22, TX0 (GPIO1), RX0 (GPIO3), D21, D19, D18, D5, TX2 (GPIO17), RX2 (GPIO16), D4, D2, D15, GND, 3V3.

## Leituras da placa e pendências
| Tema | Situação | Como confirmar |
|---|---|---|
| Revisão do silício | **ESP32-D0WD-V3, revisão v3.1** (lido com `esptool chip_id`, 2026-11-19; bicore, 240 MHz máx., cristal de 40 MHz) | confirmado |
| Tamanho real da Flash | **4 MB** (lido com `esptool flash_id`: fabricante `c4`, dispositivo `6016`; 3,3 V por strapping) | confirmado; `CONFIG_ESPTOOLPY_FLASHSIZE_4MB` |
| Driver da ponte no notebook | instalado pelo usuário; a ponte aparece como "Silicon Labs CP210x USB to UART Bridge" na porta **COM3** (a porta pode mudar em outro notebook ou porta USB) | confirmado |
| Alimentação dos módulos | módulos a **3,3 V** para que saídas analógicas não excedam a faixa do ADC | Medir com multímetro |
| Componentes do kit | 7 botões, 2 botões de volume, joystick de 2 eixos com botão, buzzer passivo | Conferir o kit |
| Sensor de impacto e IMU | opcionais; **não validados**, não presumir que existam | Testar quando houver o componente |
| Características elétricas | pull-up interno nos botões; joystick analógico; buzzer passivo via LEDC | Medir e testar |

## Mapa de GPIO adotado (menu SevenChord > Pins do Kconfig; `main/sevenchord_pins.h`)
São os valores padrão do Kconfig (todos configuráveis) e a proposta do README §3.3.6, conferida contra os 30 pinos acima:
todos os GPIO usados existem no conector. Não foi validada eletricamente.
Evita Flash (6 a 11), UART0 (1 e 3) e os pinos de *strapping* (0, 2, 5, 12, 15).
GPIO34 a 39 são só de entrada e não têm pull-up interno.

| GPIO | Função | Observação |
|---|---|---|
| 13, 14, 4, 16, 17, 18, 19 | Teclas Dó, Ré, Mi, Fá, Sol, Lá, Si | pull-up interno, ativo em nível baixo |
| 23 | Botão "−" | pull-up interno |
| 27 | Botão "+" | pull-up interno |
| 25 | Botão do joystick (modo) | pull-up interno |
| 34 | Joystick eixo X (ADC1) | só entrada |
| 35 | Joystick eixo Y (ADC1) | só entrada |
| 39 (VN) | Sensor de impacto (opcional) | só entrada, sem pull-up interno |
| 21 / 22 | I2C SDA / SCL (IMU opcional) | |
| 33 | Áudio local | Buzzer passivo ou um falante de 8 Ω e 0,5 W com resistor em série. O perfil combinado usa I2S/PWM no mesmo D33. |

Observações: o botão BOOT usa o GPIO0 e o botão EN reinicia o chip; ambos
ficam livres para uso da placa. GPIO4 (tecla Mi) e GPIO16/17 não têm função
especial no ESP32 clássico sem PSRAM, que não é usada.

O pino do **joystick eixo Y** (GPIO 35) tem de ser de ADC1; a tarefa de palhetada
recusa outro pino e explica o motivo. O pino opcional da **sonda de latência** é o
GPIO 32 (livre; só existe com `SEVENCHORD_DEBUG_LATENCY_PIN`).

## Suposições dos componentes opcionais (não validadas)
| Componente | Suposição no firmware | Como confirmar |
|---|---|---|
| MPU-6050 | endereço I2C 0x68 (AD0 em GND), `WHO_AM_I` = 0x68, faixa ±8 g (4096 LSB/g), registradores do datasheet; **modelo escolhido pelo grupo, não confirmado no kit** | `MPU-6050 ready` no log; clones podem responder outro `WHO_AM_I` e o recurso se desliga |
| Sensor de impacto | saída digital em GPIO 39 (somente entrada, sem pull-up interno); polaridade configurável (`HIT_IMPACT_ACTIVE_LOW`) | observar o nível em repouso e ao bater |


## Conferência do falante da montagem

O perfil de demonstração começa em 127/127, usa três vozes, registro uma oitava acima e reforço do falante. A foto disponível mostra a protoboard com buzzer e a outra imagem fornecida mostra o falante solto. O valor do resistor instalado e a ligação final precisam ser conferidos na montagem atual.

Com a placa desligada, siga o caminho D33 → resistor em série → um terminal do falante. O outro terminal deve retornar ao GND da própria ESP32. Confira se o trecho do trilho onde ele termina está ligado ao GND e se os contatos estão firmes. Para identificar o resistor, leia as faixas ou meça com uma perna fora do circuito. O projeto prevê 470 Ω (amarelo, violeta e marrom em um resistor de quatro faixas). Um de 4,7 kΩ atenuaria o sinal ainda mais. Mantenha a proteção em série enquanto o falante estiver no GPIO.

Se a ligação e os 470 Ω estiverem corretos, a melhoria de potência requer um amplificador apropriado para 8 Ω, com ganho limitado para o falante de 0,5 W. Para a apresentação, o buzzer passivo já validado é uma alternativa. Desligue a placa antes de trocar o transdutor e use apenas um de cada vez.
