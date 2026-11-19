# Suposições de hardware (pendentes de confirmação física)

Nada abaixo foi confirmado na placa. Nenhuma placa estava conectada durante o setup.

| Tema | Suposição atual | Como confirmar |
|---|---|---|
| Modelo da placa | ESP32 clássica (ESP32-WROOM-32), target `esp32` | Ler a serigrafia do módulo e usar identificação do chip por esptool (somente leitura) |
| Revisão do hardware | desconhecida | Saída de identificação do esptool |
| Tamanho da Flash | os defaults do projeto assumem 2 MB; o real não é conhecido | Identificação do esptool; ajustar os defaults se necessário |
| Conversor USB-UART | CP210x ou CH340 (inferência) | Gerenciador de dispositivos e a própria placa |
| Alimentação | USB da placa; módulos a **3,3 V** para que saídas analógicas não excedam a faixa do ADC | Medir com multímetro |
| Disponibilidade dos componentes | 7 botões, 2 botões de volume, joystick de 2 eixos com botão, buzzer passivo | Conferir o kit |
| Sensor de impacto e IMU | opcionais; **não validados**, não presumir que existam | Testar quando houver o componente |
| Características elétricas | pull-up interno nos botões; joystick analógico; buzzer passivo via LEDC | Medir e testar |

## Pinagem (proposta do README §3.3.6; não validada na placa)
Evita pinos de Flash (6 a 11), UART de log/gravação (1 e 3) e de *strapping* (0, 2, 5, 12, 15), e usa ADC1.

| GPIO | Função |
|---|---|
| 13, 14, 4, 16, 17, 18, 19 | Teclas Dó, Ré, Mi, Fá, Sol, Lá, Si |
| 23 | Botão "−" |
| 27 | Botão "+" |
| 25 | Botão do joystick (modo) |
| 34 | Joystick eixo X (ADC1, reserva) |
| 35 | Joystick eixo Y (ADC1) |
| 39 | Sensor de impacto (opcional, só entrada, sem pull-up interno) |
| 21 / 22 | I2C SDA / SCL (IMU opcional) |
| 26 | Buzzer passivo (LEDC) |

**Pendente:** conferir cada pino no datasheet e na placa do kit antes de escrever drivers.
