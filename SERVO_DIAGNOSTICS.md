# Motrix — diagnóstico do servo MG90S

## Alterações desta revisão

- `ServoController` adaptado para Arduino-ESP32 2.x e 3.x por meio de `PwmCompat.h` (API por canal no core 2.x e por GPIO no core 3.x).
- `MotorController` atualizado para a mesma API, pois o código do ZIP também continha chamadas LEDC antigas.
- Verificação do retorno de `ledcAttach` e `ledcWrite` no servo.
- Estado do servo incluído nas mensagens WebSocket `status` e `ack`.
- Logs de diagnóstico adicionados ao firmware e ao console do navegador.
- Monitor Serial configurado para 9600 baud.

## Parâmetros de comando

| Comando de direção | Ângulo lógico | Pulso PWM |
|---:|---:|---:|
| -100% | 45° | aproximadamente 1250 µs |
| −50% | 86° | aproximadamente 1477 µs |
| 0% pelo painel | 127° | aproximadamente 1705 µs |
| Inicialização / parada de emergência | 90° | 1500 µs |
| +50% | 168° | aproximadamente 1933 µs |
| +100% | 210° | aproximadamente 2166 µs |

A frequência é 50 Hz. Os ângulos da tabela são valores lógicos do firmware. O curso mecânico depende da montagem. Valide os extremos antes de acoplar o braço do servo.

## Procedimento de teste

1. Suspender o Motrix para que as rodas não apoiem no chão.
2. Se possível, desacoplar temporariamente o braço do servo da articulação da direção, evitando esforço mecânico ou batente.
3. Confirmar a ligação: fio de sinal do MG90S ao GPIO 23; fio vermelho a uma fonte regulada de 4,8–6,0 V; fio marrom ao GND da fonte.
4. Interligar o GND da fonte ao GND do ESP32. Não alimentar o servo pelo pino 3V3.
5. Abrir o Monitor Serial em 9600 baud e reiniciar o ESP32.
6. Procurar `[SERVO] Ready`, que informa GPIO, frequência, ângulo central e pulso calculado.
7. Conectar à rede Motrix, abrir a interface e pressionar F12 para abrir o Console do navegador.
8. Mover lentamente o controle de direção. O Console deve mostrar `[MOTRIX][TX]` e `[MOTRIX][RX]`; o Serial deve mostrar `[CONTROL]` quando o valor de direção mudar.
9. Confirmar o estado recebido: `servoInitialized=true`, ângulo lógico e largura de pulso.
10. Se os valores mudarem no software mas o servo não se mover, medir o GPIO 23 com osciloscópio ou analisador lógico. Espera-se PWM de 50 Hz, com pulsos próximos de 1.705 µs no comando 0%, 1.250 µs em −100% e 2.166 µs em +100%.

## Como interpretar

- Não aparece `[SERVO] Ready`: falha na associação do PWM ao GPIO 23; verificar inicialização e compatibilidade do framework.
- O navegador não mostra `[MOTRIX][TX]`: problema na interação da interface.
- Há `[TX]`, mas não há `[RX]`/ack: investigar conexão WebSocket e processamento no firmware.
- O Serial recebe `[CONTROL]`, mas `servoInitialized=false`: controlador não inicializado.
- Ângulo/pulso mudam no Serial e no status, mas não há PWM no GPIO 23: investigar configuração LEDC, pino e placa.
- PWM está presente no GPIO 23, mas o servo não se move: investigar alimentação, GND comum, integridade do servo e conexão física do fio de sinal.
- PWM e alimentação estão corretos, mas a direção trava: verificar montagem, horn, articulação e limites mecânicos.

Os logs confirmam o que o firmware calculou e recebeu; eles não substituem a medição elétrica do sinal nem comprovam a corrente/tensão efetiva no conector do servo.

## Relação entre direção e propulsão

O servo executa o esterçamento. A propulsão mantém o mesmo sentido lógico e duty nas duas pontes em qualquer posição da direção.
