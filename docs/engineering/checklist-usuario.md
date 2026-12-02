# Checklist do que depende de uma pessoa

O que dava para fazer por software já está feito e verificado em PC e no QEMU. Os itens abaixo
exigem mãos, ouvidos, outro equipamento ou uma permissão no GitLab. Cada item termina com o
**critério de pronto**: só marque como feito quando ele for observado. **Não preencha nenhuma
tabela de `bench-validation.md` com valores que você não mediu.**

Convenções: "placa" é a ESP32 DevKit V1; "USB" é o cabo que liga a placa ao notebook (porta COM3);
os comandos são para o PowerShell 7, na pasta do repositório.

---

## 1. Consertar o GND da metade direita da protoboard (FEITO em 2026-11-27: "−" e "+" registraram 3 apertos cada)

**Por quê.** Na bancada, "−" (GPIO 23) e "+" (GPIO 27) nunca geraram um aperto, embora os pinos
funcionem. O defeito é o lado GND desses dois botões. O buzzer fica nessa mesma metade, então é
provável (hipótese) que ele esteja sem GND pelo mesmo motivo.

**Passo a passo (com o USB desconectado):**
1. Olhe a protoboard de cima. Na borda direita há duas linhas de furos, uma com faixa **azul (−)**
   e uma com faixa **vermelha (+)**. Em muitas protoboards, essas linhas **têm um corte no
   meio**: a metade de cima e a de baixo não estão ligadas entre si.
2. Descubra em qual metade estão os fios curtos marrom e cinza dos botões "−" e "+" e o fio de
   GND do buzzer.
3. Pegue um jumper e ligue **um furo da linha azul dessa metade** a um pino **GND** da ESP32
   (há um GND ao lado do VIN, na lateral esquerda, e outro ao lado do 3V3, na lateral direita).
4. Se o buzzer e os botões estiverem em metades diferentes, use um segundo jumper para unir as
   duas metades da linha azul.
5. Confira, sem ligar nada: cada fio de GND de botão e do buzzer termina em um furo da linha azul
   da metade que você ligou ao GND.

**Pronto quando:** você aperta "−" e "+" e a captura mostra `button 7 pressed` e `button 8 pressed`
(passo 2 abaixo), e o buzzer toca o toque de boot (passo 3).

## 2. Testar os botões de volume com o log de entrada (FEITO em 2026-11-27)

1. Reconecte o USB. Grave o perfil de teste: `.\scripts\dev.ps1 hw-flash -Port COM3`
2. Capture 60 s: `.\scripts\dev.ps1 log -Port COM3 -Seconds 60 -Reset`
3. **Durante a captura**, aperte "−" 3 vezes e "+" 3 vezes, com 1 s entre os apertos.
4. Procure as linhas `button 7 pressed` ("−") e `button 8 pressed` ("+"). O botão do joystick
   é o `button 9`; as teclas de acorde são `button 0` a `button 6`.
5. Quando terminar, regrave o firmware final: `.\scripts\dev.ps1 flash -Port COM3`

**Pronto quando:** aparecem 3 apertos de `button 7` e 3 de `button 8`.

## 3. Ouvir o buzzer (feito em 2026-11-27: toque de boot e palhetada aprovados pelo usuário; buzzer no GPIO 33)

1. Com o firmware final gravado (`dev.ps1 flash -Port COM3`), aperte o botão **EN** (reset) da
   placa e **ouça**: ao ligar, o buzzer toca quatro notas subindo (dó, mi, sol, dó). Depois toca
   um tom grave curto ("desconectado").
2. **Para tocar uma nota (modo palhetada, o padrão):** segure uma tecla de acorde e mova o
   joystick para cima ou para baixo, passando pelas posições (cada zona é uma corda). Cada
   corda soa como uma nota do buzzer, uma oitava acima da nota MIDI.
3. **Modo botão:** clique o joystick (aperto no eixo). Dois bipes iguais avisam o modo botão; nesse
   modo a tecla toca o acorde inteiro enquanto você a segura. Clique de novo para voltar.
4. Se o toque de boot **não** soa, confira o buzzer: precisa ser **passivo** (sem eletrônica
   interna), com o fio positivo (o do "+" marcado no corpo) no **GPIO 33** (D33) e o outro no GND.
   Um buzzer **ativo** só apita um tom fixo e não toca notas.

**Pronto quando:** você ouve o toque de boot e, ao palhetar, ouve notas diferentes por corda.
Se soar fraco, aproxime o ouvido e diga se o volume é aceitável; outra oitava pode ser ajustada
(`CONFIG_SEVENCHORD_BUZZER_OCTAVE_SHIFT`).

## 4. Ouvir o instrumento tocando pelo PC (sem Bluetooth) (FEITO em 2026-11-27)

O firmware envia cada mensagem MIDI também pelo cabo USB (linhas `~M ...`), e um programa do PC
toca no sintetizador do Windows.

1. Teste o som do PC (sem a placa): `.\scripts\dev.ps1 pc-synth-test`. Na primeira vez ele cria
   o ambiente `build-tools\venv` e baixa pacotes (precisa de internet). Você deve **ouvir um
   acorde de dó maior**. Se não ouvir, aumente o volume do Windows e confira a saída de áudio.
2. Com o firmware final na placa e o USB ligado: `.\scripts\dev.ps1 pc-synth -Port COM3 -Seconds 600`
3. Segure uma tecla de acorde e palhete com o joystick. Cada corda toca no PC. Ctrl+C encerra
   (o programa manda "todas as notas desligadas" ao sair).
4. Não rode o `pc-synth` junto com outro programa que use a COM3 (monitor serial, `dev.ps1 log`).

**Pronto quando:** você ouve as cordas no PC, trocar de tecla troca o acorde e parar de palhetar
silencia as notas (nenhuma nota fica presa).

## 4b. Modos de jogo e direção do joystick (FEITO em 2026-11-27, relato do usuário)
Acorde com a tecla segurada e direção (baixo = menor, esquerda = sustenido, direita = bemol, cima = normal), clique curto (acorde ↔ nota seca), clique longo (palhetada), volume com bipes. A palhetada e os lados do sustenido/bemol também foram testados e aprovados pelo usuário. Pendente: teste de 30 min (o usuário fará), latência externa e folga de pilha.

## 5. Som no celular por BLE MIDI (a arquitetura principal) (PARCIAL em 2026-11-27: a placa envia o MIDI ao celular via MIDI BLE Connect, mas o app sintetizador testado não tocou; falta achar um app que receba MIDI de entrada)

O nRF Connect já mostrou as mensagens chegando. Para **ouvir**, o celular precisa de um app
sintetizador que aceite BLE MIDI. Procure na Play Store um app de sintetizador MIDI com
SoundFont (por exemplo "FluidSynth MIDI Synthesizer" ou "MIDI BLE Connect" + um sintetizador).
Não testei nenhum deles; o nome é só sugestão.
1. Placa ligada, desconecte o nRF Connect (a placa aceita uma conexão por vez).
2. No app, procure dispositivos Bluetooth LE MIDI e conecte em **SevenChord**.
3. Ouça os acordes palhetando. O som completo (polifonia) vem do celular; o buzzer só faz o arpejo.

**Pronto quando:** você ouve os acordes no celular. Anote o app usado e o modelo do celular.

## 6. Bluetooth do PC (MediaTek MT7921)

O Windows lista o "SevenChord (Bluetooth MIDI)", mas a conexão não se completa (o log da placa
não mostra nenhuma tentativa chegando). O celular conecta, então o problema está no lado do PC
(hipótese, não comprovada).
1. Atualize o driver do Bluetooth do notebook pelo site do fabricante do notebook.
2. Remova o dispositivo em Configurações > Bluetooth e dispositivos, desligue e ligue o Bluetooth
   do Windows e reinicie o notebook; pareie de novo.
3. Se persistir, teste com um adaptador USB Bluetooth 5.0 de outra marca.
4. Para conferir: `.\scripts\dev.ps1 midi-monitor -Seconds 60` com o celular **desconectado** da placa.

**Pronto quando:** o monitor mostra notas chegando pelo Bluetooth do PC. Enquanto isso, o item 4
(cabo USB) cobre o som no PC.

## 7. Alimentação estável e teste de 30 minutos

A placa já reiniciou por **brown-out** (a tensão cai nos picos do rádio) com o USB do notebook.
**Não desligue o detector de brown-out.**
1. Use um carregador de parede ou power bank com cabo **curto e de dados** (ou um hub USB
   alimentado).
2. Se ainda reiniciar, ponha um capacitor de 100 a 470 µF entre 3V3 e GND, perto da placa
   (perna comprida no 3V3; o traço do capacitor eletrolítico marca o negativo).
3. Com o celular conectado e notificações ligadas, deixe rodar 30 minutos tocando de vez em quando
   (ou use o perfil de bancada: `dev.ps1 bench-flash -Port COM3`, e regrave o final depois).
4. Capture o log: `.\scripts\dev.ps1 log -Port COM3 -Seconds 1900 -Reset -LogFile teste30.log`
   (o arquivo não deve ser versionado). Procure `Brownout`: **0** ocorrências é o critério.

**Pronto quando:** 30 minutos seguidos sem `Brownout`, sem reinício e sem nota presa. Registre a
duração exata em `docs/engineering/bench-validation.md`.

## 8. Latência externa (DISPENSADO pelo grupo em 2026-11-27; opcional, exige instrumento)

Precisa de analisador lógico ou osciloscópio. O pino de depuração é o GPIO 32 (ligue
`CONFIG_SEVENCHORD_DEBUG_LATENCY_PIN`); a medida é do aperto até o pino mudar. Meta do trabalho:
30 ms. Sem o instrumento, a tabela fica como "Não medido".

## 9. Branch padrão `main` no GitLab (precisa de permissão de Maintainer)

1. No projeto do GitLab: **Configurações > Repositório > Padrões de branch**.
2. Escolha `main` como branch padrão e salve.
3. Se a página der 404, sua conta não tem permissão: peça a quem for Maintainer.

**Pronto quando:** a página inicial do projeto abre em `main`.

## 10. Conferências finais desta revisão (2026-12-02)

1. **Acordes simultâneos no buzzer em `D33`:** com o firmware padrão gravado (`.\scripts\dev.ps1 flash -Port COM3`), segure cada tecla (C..B) no modo `BUTTON` e confirme de ouvido que as **3 notas do acorde soam juntas** (simultâneas, sem arpejar uma de cada vez) e variam de altura/qualidade com o joystick.
2. **Alto-falante de 8 Ω + amplificador PAM8403 (quando montar):** siga o esquema RC em [`audio.md`](audio.md), grave `.\scripts\dev.ps1 speaker-flash -Port COM3` e teste o volume e os acordes simultâneos na oitava natural.
3. **Visor Web por USB e Bluetooth:** abra [sevenchord-visor.vercel.app](https://sevenchord-visor.vercel.app/) no desktop (**Conectar USB**) e no Chrome do Android (**Conectar Bluetooth** → `SevenChord`), confirme a troca para o **Violão de 6 cordas** no modo Palhetada e o controle de *Noite Feliz* (tocar / parar / repetir).
4. **Proteção de branch no GitHub e gravação do vídeo:** ative *Branch protection* na `main` exigindo o workflow `CI` e grave o vídeo de 10–12 min seguindo o roteiro de [`trabalho-final.md`](trabalho-final.md).

---

## O que não precisa de você
Os testes de host, o simulador, o firmware final e os documentos já foram feitos por software.
A única coisa que não dá para provar por software é o **som**: só você confirma ouvindo.
