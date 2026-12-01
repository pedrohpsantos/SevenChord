# Pendências da entrega

| Item | O que o grupo precisa fazer | Evidência de conclusão |
| --- | --- | --- |
| Categoria B | Confirmar com o professor a equivalência entre joystick, controles e síntese musical e a trilha de interação em tempo real. Se a aprovação já ocorreu, registrar data e referência. | Confirmação do professor. |
| Demonstração sem fio na montagem final | Usar o perfil combinado, conectar o Android, habilitar notificações, tocar, desconectar, tocar localmente e reconectar. O visor USB ajuda a acompanhar o estado. | Registro de notas antes e depois da reconexão e som local durante a queda. |
| Apresentação | Gravar o toque real, a saída acústica e a interrupção/retomada sem fio. Usar o [vídeo técnico de evidências](evidencias/demonstracao.webm) e o roteiro como apoio. | Vídeo do ciclo completo, com duração de até 15 minutos. |

A [matriz da disciplina](trabalho-final.md) reúne os critérios e o [registro de bancada](bench-validation.md) separa ensaios reais, simulados e ainda pendentes.

## Limites conhecidos

- O falante de 8 Ω no D33 com resistor em série soa baixo aos ouvidos do usuário. O perfil já inicia em 127. Um ganho acústico substancial requer estágio amplificador dimensionado para o falante de 0,5 W. O resistor em série protege o GPIO nesta montagem.
- O enlace BLE no notebook apresentou brown-outs em ensaios anteriores. O maior trecho contínuo registrado foi de 15,1 minutos. O detector permanece ligado. A exigência do enunciado é demonstrar a perda e a retomada da comunicação. O ensaio de 30 minutos é uma meta interna do grupo.
- A latência acústica ponta a ponta, os sensores opcionais e a potência acústica seguem sem medição. O histórico dos perfis anteriores está no [setup](setup.md).
