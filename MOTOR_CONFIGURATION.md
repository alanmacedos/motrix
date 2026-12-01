# Motrix — configuração de motores e direção

## Propulsão

O firmware utiliza dois módulos DRV8833, um por eixo. Cada módulo controla os motores esquerdo e direito do respectivo eixo.

| Driver | Motor | Entradas DRV8833 | GPIO ESP32 |
|---|---|---|---|
| Dianteiro | Dianteiro esquerdo | IN1 / IN2 | 26 / 27 |
| Dianteiro | Dianteiro direito | IN3 / IN4 | 14 / 25 |
| Traseiro | Traseiro esquerdo | IN1 / IN2 | 16 / 17 |
| Traseiro | Traseiro direito | IN3 / IN4 | 18 / 19 |
| Dianteiro | SLEEP | SLEEP | 33 |
| Traseiro | SLEEP | SLEEP | 32 |

Os oito sinais de entrada utilizam PWM de 20 kHz e resolução de 8 bits, pela API LEDC do Arduino-ESP32 3.x. Cada motor recebe o mesmo comando de propulsão; a direção é feita mecanicamente pelo servo dianteiro, não por mistura diferencial dos motores.

## Modos de tração

- `4x4`: os dois drivers ficam disponíveis e os quatro motores recebem o comando.
- `fwd`: somente o driver dianteiro é habilitado.
- `rwd`: somente o driver traseiro é habilitado.

A aceleração e a ré são combinadas como `throttle - reverse`. Se ambos os controles estiverem ativos, prevalece a diferença entre eles. Os comandos são limitados a -100..100.

## Servo de direção MG90S

| Sinal | GPIO |
|---|---:|
| PWM do MG90S | 23 |

O firmware define o centro em 90° e os limites iniciais em 45° e 135° (90° de curso total). O PWM opera a 50 Hz. A faixa de pulso inicial é conservadora, de 1000 a 2000 µs, correspondendo a 0°–180° na escala lógica do firmware.

Alimente o servo por uma fonte regulada externa dimensionada para o servo. Una o GND da fonte ao GND do ESP32. Não alimente o MG90S pelo pino 3V3 do ESP32. Os limites angulares e a centralização precisam ser validados mecanicamente antes de colocar as rodas no chão.

## Segurança dos motores

- Os dois pinos SLEEP iniciam em LOW.
- Os drivers só são habilitados quando o modo de tração selecionado requer movimento.
- Desconexão WebSocket, comando de parada ou timeout interrompem a propulsão e colocam os drivers em SLEEP.
- O timeout de comandos é de 500 ms.
- As constantes `*_INVERTED` em `src/MotorController.cpp` permitem corrigir individualmente o sentido de cada motor.

Faça a primeira verificação com o veículo suspenso e velocidade baixa. Nunca altere a fiação com a alimentação conectada.
