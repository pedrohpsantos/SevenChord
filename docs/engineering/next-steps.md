# Pendências da entrega

| Item | O que o grupo precisa fazer | Evidência de conclusão |
| --- | --- | --- |
| Demonstração sem fio na montagem final | O Android completou a queda e a retomada. Confirmar o som local durante a queda com o buzzer substituto. Anexar o vídeo ou o log do celular para complementar o [registro serial da montagem](evidencias/android-reconexao.txt). | Registro de notas antes e depois da reconexão e som local durante a queda. |
| Apresentação | Gravar o toque real, a saída acústica e a interrupção/retomada sem fio. Usar o [vídeo técnico de evidências](evidencias/demonstracao.webm) e o roteiro como apoio. | Vídeo do ciclo completo, com duração de até 15 minutos. |

A categoria B foi aceita pelo professor segundo o grupo em 01/12/2026. A [matriz da disciplina](trabalho-final.md) reúne os critérios e o [registro de bancada](bench-validation.md) separa ensaios reais, simulados e ainda pendentes.

## Limites conhecidos

- O falante de 8 Ω no D33 com resistor em série soa baixo aos ouvidos do usuário. O perfil já inicia em 127. Um ganho acústico substancial requer estágio amplificador dimensionado para o falante de 0,5 W. O resistor em série protege o GPIO nesta montagem.
- O enlace BLE no notebook apresentou brown-outs em ensaios anteriores. O maior trecho contínuo registrado foi de 15,1 minutos. O detector permanece ligado. A exigência do enunciado é demonstrar a perda e a retomada da comunicação. O ensaio de 30 minutos é uma meta interna do grupo.
- A latência acústica ponta a ponta, os sensores opcionais e a potência acústica seguem sem medição. O histórico dos perfis anteriores está no [setup](setup.md).
