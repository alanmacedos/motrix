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

Os oito sinais de entrada utilizam PWM de 20 kHz e resolução de 8 bits, pela API LEDC do Arduino-ESP32 3.x. Além do esterçamento mecânico pelo servo dianteiro, a implementação atual também aplica uma mistura diferencial: `steering` é somado à velocidade do lado esquerdo e subtraído da velocidade do lado direito, com normalização para limitar os valores. Assim, o comando de direção influencia simultaneamente o servo e a velocidade relativa dos motores. Essa estratégia deve ser confirmada como intencional para a geometria do Motrix.

## Modos de tração

- `4x4`: os dois drivers ficam disponíveis e os quatro motores recebem o comando.
- `fwd`: somente o driver dianteiro é habilitado.
- `rwd`: somente o driver traseiro é habilitado.

A aceleração e a ré são combinadas como `throttle - reverse`. Se ambos os controles estiverem ativos, prevalece a diferença entre eles. Os comandos são limitados a -100..100.

## Servo de direção MG90S

| Sinal | GPIO |
|---|---:|
| PWM do MG90S | 23 |

O firmware define o centro em 90° e os limites iniciais em 45° e 135° (90° de curso total). O PWM opera a 50 Hz. O datasheet indica 1.000 µs para um extremo, 1.500 µs para o centro e 2.000 µs para o outro extremo. Para preservar a mecânica da direção, o firmware limita inicialmente o ângulo lógico a 45°–135°, produzindo aproximadamente 1.250–1.750 µs.

Alimente o servo por uma fonte regulada externa dimensionada para o servo. Una o GND da fonte ao GND do ESP32. Não alimente o MG90S pelo pino 3V3 do ESP32. Os limites angulares e a centralização precisam ser validados mecanicamente antes de colocar as rodas no chão.

## Segurança dos motores

- Os dois pinos SLEEP iniciam em LOW.
- Os drivers só são habilitados quando o modo de tração selecionado requer movimento.
- Desconexão WebSocket, comando de parada ou timeout interrompem a propulsão e colocam os drivers em SLEEP.
- O timeout de comandos é de 500 ms.
- As constantes `*_INVERTED` em `src/MotorController.cpp` permitem corrigir individualmente o sentido de cada motor.

Faça a primeira verificação com o veículo suspenso e velocidade baixa. Nunca altere a fiação com a alimentação conectada.

## Diagnóstico do servo

- Monitor Serial: configurar em **115200 baud**. As mensagens usam os prefixos `[SERVO]`, `[CONTROL]`, `[WS]` e `[SAFETY]`.
- Navegador: abrir as ferramentas de desenvolvedor (F12) e consultar a aba **Console**. Os registros `[MOTRIX][TX]` mostram os comandos enviados; `[MOTRIX][RX]` mostra confirmações e estado do PWM.
- O estado periódico informa se o servo foi inicializado, ângulo lógico e largura de pulso calculada. Isso confirma o processamento do firmware, mas não comprova eletricamente a presença do sinal no GPIO.
- Para verificar o sinal físico, medir GPIO 23 com osciloscópio ou analisador lógico: frequência próxima de 50 Hz e pulso central próximo de 1.500 µs.
