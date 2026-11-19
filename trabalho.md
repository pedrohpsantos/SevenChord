# Trabalho 2 - 2026-2

## 1. Objetivos

Este trabalho tem como objetivo a realização de um estudo teórico sobre um produto embarcado existente, identificando suas principais funções, como é construído e quais são seus principais componentes de hardware e de software. Em seguida, deve ser feita uma proposta para reproduzir total ou parcialmente o mesmo produto utilizando uma ESP32 e sensores simples disponíveis no ecossistema ESP32.

A proposta é que o grupo compreenda as tecnologias envolvidas, levante a bibliografia acadêmica e técnica relacionada, e proponha um modelo conceitual de implementação que possa servir de base para um projeto prático para o Trabalho Final da Disciplina.

O trabalho deve ser realizado em grupos de no máximo 4 integrantes.

Link para página de exemplos de projetos dos semestres anteriores
[https://projetos.fse.lappis.rocks/](https://projetos.fse.lappis.rocks/)

## 2. Seleção do sistema embarcado

Cada grupo deve selecionar um produto comercial que seja um sistema embarcado, que utilize sensores e atuadores.

Exemplos de categorias possíveis:  
	•	Termostatos inteligentes, estações meteorológicas, smart locks, dispositivos vestíveis;  
	•	Sistemas de irrigação automatizada;  
	•	Mini robôs móveis com sensores de distância;  
	•	Medidores ambientais ou de energia;  
	•	Dispositivos de automação residencial.  

**Sugestão**: Pesquisem a documentação dos produtos e dêem preferência para produtos mais antigos ou com documentação mais aberta. Produtos muito fechados têm documentação muito restrita.

## 3. Informações a serem levantadas sobre o sistema

Descreva, de modo resumido, o produto em estudo com suas principais funções, aplicações e segmento no mercado, bem como documente com fotos, ilustrações e diagramas.

O relatório deve conter os seguintes tópicos:

### 3.1 Descrição do produto selecionado

- Funções principais, público-alvo e contexto de uso;
- Segmento de mercado e aplicações;
- Fotos, ilustrações e diagramas do produto (inclusive de sua parte interna / placa, quando disponível);
- Tecnologias de comunicação e controle embarcadas.

### 3.2 Análise técnica detalhada: listagem de características

Faça um detalhamento das características específicas do produto conforme a listagem abaixo. Cada produto pode ou não possuir todas as características listadas, mas **todas as características encontradas devem ser incluídas**. Caso uma característica não se aplique ao produto (ou não tenha sido possível identificá-la), isso deve ser explicitamente indicado.

> **Importante**: Para **cada característica** levantada é obrigatório indicar a **fonte da informação** (referência bibliográfica), podendo ser uma nota técnica do fabricante, datasheet de componentes, site de especificações do fabricante, manual do produto, análises de desmontagem (*teardown*), registros de certificação (ex.: FCC ID, Anatel) ou outras fontes de informação verificadas. Insira o link da referência junto à característica e inclua a referência completa ao final do trabalho.

#### **Listagem de características**:

1. **Unidade de processamento**: Microcontrolador (MCU) ou Microprocessador (MPU), incluindo características como:  
   1.1 Fabricante e modelo do chip;  
   1.2 Arquitetura (ex.: ARM Cortex-M, ARM Cortex-A, Xtensa, RISC-V, AVR) e número de núcleos;  
   1.3 Frequência de clock;  
   1.4 Co-processadores ou unidades dedicadas (DSP, FPU, aceleradores de IA, co-processadores de baixo consumo).

2. **Memória**:  
   2.1 RAM (memória volátil): tipo e capacidade;  
   2.2 ROM / Flash (memória não volátil): tipo, capacidade, se interna ou externa ao chip;  
   2.3 Memória EEPROM (separada ou embutida).

3. **Sistema Operacional**:  
   3.1 Tipo: GPOS (ex.: Linux embarcado, Android), RTOS (ex.: FreeRTOS, Zephyr, ThreadX) ou sem sistema operacional (*bare-metal*);  
   3.2 Versão / distribuição utilizada, quando identificável.

4. **Sensores e Atuadores**:  
   4.1 **Sensores**: detectam variáveis do ambiente como temperatura, umidade, pressão, luz, proximidade, movimento, etc., e enviam esses dados ao processador. Indicar modelo e fabricante de cada sensor, quando possível;  
   4.2 **Atuadores**: dispositivos que recebem comandos do processador para realizar ações físicas, como motores, LEDs, relés, válvulas, buzzers, etc.;  
   4.3 **Conexão com a MCU/MPU**: forma de conexão de cada sensor/atuador — via GPIOs, entradas analógicas, barramentos de comunicação (I2C, SPI, 1-Wire, UART) ou mesmo comunicação sem fio em dispositivos IoT.

5. **Interfaces de Comunicação com fio**:  
   5.1 I2C, SPI, UART, CAN, USB, Ethernet, RS-485, etc.

6. **Interfaces de Comunicação sem fio**:  
   6.1 Wi-Fi, Bluetooth / BLE, Thread, Matter, Zigbee, Z-Wave, LoRaWAN, Cat-M, NB-IoT, UWB, NFC, etc.;  
   6.2 Chips / módulos de rádio utilizados e protocolos de aplicação (ex.: MQTT, HTTP, CoAP), quando identificáveis.

7. **Unidades de Entrada/Saída (I/O)**:  
   7.1 **GPIO** (*General Purpose Input/Output*): entradas e saídas programáveis para interagir com sensores e atuadores;  
   7.2 **ADC/DAC** (Conversor Analógico-Digital e Digital-Analógico): converte sinais analógicos de sensores para digitais e vice-versa (indicar resolução, quando possível);  
   7.3 **PWM** (*Pulse Width Modulation*): utilizado para controlar dispositivos analógicos, como motores ou LEDs, modulando o sinal de saída.

8. **Fonte de Energia e Sistema de Alimentação**:  
   8.1 **Tipos**: baterias (Li-ion, LiPo, NiMH, alcalinas) para dispositivos portáteis, alimentação direta (rede elétrica, fonte externa, USB) em sistemas fixos, automotivos ou industriais;  
   8.2 **Gerenciamento de Energia** (PMIC): controla e regula a distribuição de energia para os componentes;  
   8.3 **Técnicas de economia de energia**: modos de baixo consumo (*sleep*, *deep sleep*), *wake-up* por eventos, etc.;  
   8.4 **Backup de Energia**: capacitores ou baterias de backup em sistemas que precisam de armazenamento de dados seguro;  
   8.5 **Circuitos de reset**: garantem que o sistema inicialize corretamente e permitem o reset automático em caso de falha (ex.: *watchdog*);  
   8.6 **Supervisores de Energia**: monitoram a tensão de alimentação e reiniciam o sistema caso uma queda de tensão comprometa sua integridade (*brown-out*).

9. **Firmware e Atualizações**:  
   9.1 **Firmware**: código de baixo nível que controla o hardware e gerencia as operações básicas do dispositivo;  
   9.2 **Atualizações Over-the-Air (OTA)**: suporte a atualizações de firmware remotamente.

10. **Unidade de Proteção e Segurança**:  
    10.1 **Criptografia**: hardware de criptografia embutido para proteger dados (ex.: AES, SHA, RSA/ECC por hardware);  
    10.2 **Hardware Security Module (HSM)** / *Secure Element*: armazena chaves e credenciais com segurança;  
    10.3 **Secure Boot e criptografia da Flash**: garantem que apenas firmware autenticado seja executado;  
    10.4 **Outras características de Segurança**: autenticação, controle de acesso e uso de VPNs ou TLS para comunicação segura.

11. **Armazenamento Externo**:  
    11.1 Cartões SD, NAND flash, eMMC, HDD/SSD (em sistemas maiores).

12. **Interface com o Usuário (UI)**:  
    12.1 **Displays**: OLED, LCD, e-paper, LEDs segmentados para feedback visual;  
    12.2 **Botões e Sensores de Toque**: usados para entrada de comandos;  
    12.3 **Outras interfaces**: indicadores sonoros, comandos de voz, aplicativos móveis ou interfaces web.

**Sugestão de formato**: para facilitar a leitura e a avaliação, as características podem ser apresentadas em tabelas, por exemplo:

| Característica         | Descrição no produto                          | Fonte    |
| ---------------------- | --------------------------------------------- | -------- |
| Unidade de processamento | Ex.: MCU XYZ, ARM Cortex-M4, 80 MHz          | [1](#ref1) |
| Memória RAM            | Ex.: 256 KB SRAM                              | [2](#ref2) |
| ...                    | ...                                           | ...      |

Ao final da listagem, destaque as **tecnologias críticas** do produto (ex.: protocolos sem fio, sistemas operacionais embarcados, técnicas de economia de energia, segurança), ou seja, aquelas sem as quais o produto não seria viável.

### 3.3 Proposta de reprodução com ESP32

- Descrição conceitual de como as funcionalidades poderiam ser implementadas usando a ESP32 e componentes compatíveis com o ecossistema ESP-IDF;
- Mapeamento entre as características levantadas na seção 3.2 e os recursos equivalentes na ESP32 (processamento, memória, sistema operacional — FreeRTOS, comunicação, I/O, energia, segurança, etc.) e nos sensores/atuadores da [Lista de Sensores e Atuadores Disponíveis](/Lista_de_Sensores.md);
- Diagrama conceitual do sistema (pode ser esquemático ou em diagrama de blocos);
- Limitações e desafios esperados (quais funcionalidades não poderão ser reproduzidas ou serão reproduzidas de forma simplificada).

### 3.4 Pesquisa bibliográfica e tecnológica

Realizar uma pesquisa em publicações acadêmicas sobre:

- 4 artigos científicos que detalhem uma ou mais de uma das principais tecnologias que viabilizam a existência do produto;
- 4 artigos científicos sobre aplicação / uso do produto.

Obs.: Pesquise em bases de pesquisas acadêmicas (Periódicos Capes, Scopus, IEEExplore, etc.), **artigos científicos publicados em revistas científicas** (Journals).

Exemplos: Artigos sobre uma arquitetura de processador, sobre um protocolo de comunicação, sistemas operacionais, etc.

Para cada artigo faça um breve resumo dos aspectos mais importantes do trabalho e sua aplicação relacionada a sistemas embarcados.

### 3.5 Comparativo com produtos similares

Liste pelo menos 5 produtos de mercado relacionados (mesma categoria) seja da mesma geração (época) ou de gerações diferentes na história do produto.

Faça uma tabela que compare as principais especificações e características de cada um dos produtos relacionados com o produto sendo estudado, utilizando como base os itens da [listagem de características](#listagem-de-características).

## 4. Formato da Entrega

O trabalho deve ser todo elaborado em um repositório (git) como fork deste repositório e todo o conteúdo deve estar em Markdown.

O trabalho deve ser todo desenvolvido em uma pasta com o nome do produto para que possa ser submetido como MR a este repositório.

**Data de Entrega: 03/11/2026**

### Orientações específicas

1. **Identificação**:

- No corpo do texto do projeto deve constar o Nome Completo e Matrícula de cada integrante do grupo.

2. **Formato dos arquivos**:
    - Todos os arquivos devem ser inseridos em uma pasta do repositório criado a partir do FORK do repositório original do trabalho;  
    - A Pasta principal deve ser nomeada com o nome Abreviado do Produto (sem acento ou espaços);  
    - Arquivos de texto devem estar em Markdown;  
    - O arquivo principal em Markdown dentro da pasta do produto deve ter o nome padrão `README.md`. O trabalho pode ser estruturado em mais de um arquivo mas o principal deve seguir este padrão para poder ser indexado externamente;  
    - Arquivos auxiliares de imagens podem ser usados em qualquer formato padrão que possa ser renderizado pelo Gitlab (JPG, PNG, PDF);  

3. **Descrição do produto**: insiram uma ou mais fotos do produto escolhido na descrição do mesmo.  

4. Na **listagem das características** insiram, para cada item, o link da referência bibliográfica onde constam os detalhes documentados, além de inserir ao final do trabalho a referência bibliográfica completa.  

5. **Artigos acadêmicos**:  
    - Cada artigo deve ser apresentado com um resumo sobre o que o mesmo contribui ou como se relaciona com o produto apresentado.  
    - Insiram o link do PDF do artigo original no arquivo markdown.  
    - **Atenção**: Não façam upload do PDF para o repositório.  

## Critérios de Avaliação

| Item                                                                    | Peso |
| ----------------------------------------------------------------------- | ---- |
| Descrição geral do produto                                              | 10%  |
| Descrição detalhada incluindo referências bibliográficas de cada item   | 25%  |
| Proposta de implementação                                               | 25%  |
| Artigos acadêmicos                                                      | 30%  |
| Produtos relacionados                                                   | 10%  |


## Links dos Trabalhos de Semestres anteriores:

- [Lista de Sensores e Atuadores Disponíveis](/Lista_de_Sensores.md)

- [Trabalho 2026/1](https://gitlab.com/fse_fga/trabalhos-semestres-anteriores/trabalhos-2026_1/trabalho-2-2026-1)  
- [Trabalho 2025/2](https://gitlab.com/fse_fga/trabalhos-semestres-anteriores/trabalhos-2025_2/trabalho-2-2025-2)   
- [Trabalho 2025/1](https://gitlab.com/fse_fga/trabalhos-semestres-anteriores/trabalhos-2025-1/trabalho-1-2025-1)  
- [Trabalho 2024/2](https://gitlab.com/fse_fga/trabalhos-semestres-anteriores/trabalhos-2024_2/trabalho-1-2024-2)
