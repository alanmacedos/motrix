# Motrix — configuração de propulsão e direção

## Arquitetura de propulsão

O Motrix utiliza **um único módulo DRV8833** para comandar os quatro motores DC. O circuito integrado possui duas pontes H independentes:

- **Ponte A (AIN1/AIN2):** os dois motores do lado esquerdo, ligados em paralelo.
- **Ponte B (BIN1/BIN2):** os dois motores do lado direito, ligados em paralelo.

Cada par de motores recebe o mesmo sinal de velocidade e sentido. Os lados esquerdo e direito são controlados independentemente. O servo MG90S continua realizando o esterçamento mecânico, com auxílio diferencial dos motores.

| DRV8833 | Entradas | GPIO ESP32 | Carga conectada |
|---|---|---:|---|
| Ponte A | AIN1 / AIN2 | 25 / 26 | Dois motores esquerdos em paralelo |
| Ponte B | BIN1 / BIN2 | 27 / 14 | Dois motores direitos em paralelo |
| Controle | nSLEEP | 33 | Habilitação comum do DRV8833 |

O pino nSLEEP habilita ou coloca o circuito integrado inteiro em baixo consumo. Como há apenas um driver, os dois lados compartilham essa habilitação.

## Teste de bancada com a pinagem de `e54f5b7`

O ambiente `drv8833-bancada` usa a mesma ordem de entradas do DRV8833 dianteiro de `e54f5b7`. O firmware continua com um único driver, com a ponte A para o lado esquerdo e a ponte B para o lado direito. Os dois ambientes usam o mesmo controle 4×4 e a mesma assistência diferencial.

O commit antigo chamava a API LEDC do Arduino-ESP32 3.x diretamente. Os dois ambientes compartilham a plataforma atual, que usa o Arduino-ESP32 2.0.17, e a camada `PwmCompat.h` converte cada GPIO em seu canal LEDC nesse core. Assim, a comparação entre os ambientes mantém a mesma implementação do PWM e altera apenas a correspondência entre os GPIOs e as entradas do driver.

| Entrada no módulo | `esp32doit-devkit-v1` | `drv8833-bancada` |
|---|---:|---:|
| IN1 / AIN1 | GPIO 25 | GPIO 26 |
| IN2 / AIN2 | GPIO 26 | GPIO 27 |
| IN3 / BIN1 | GPIO 27 | GPIO 14 |
| IN4 / BIN2 | GPIO 14 | GPIO 25 |
| nSLEEP | GPIO 33 | GPIO 33 |

Confira qual coluna corresponde às ligações de sinal da bancada com a alimentação desligada. Na foto do módulo, `EEP` aparece ao lado de `J1`. Antes de ligar o GPIO 33, confirme que esse terminal é o nSLEEP e que a configuração de `J1` permite controlá-lo pelo GPIO, conforme o [guia elétrico](HARDWARE_CONFIGURATION.md#ligação-dos-motores-ao-drv8833).

Selecione a porta da sua ESP32 no lugar de `COM5`, se necessário. Grave a interface em LittleFS se a placa ainda estiver com a interface de outra versão.

```powershell
pio run -e drv8833-bancada -t upload --upload-port COM5
pio run -e drv8833-bancada -t uploadfs --upload-port COM5
pio device monitor -e drv8833-bancada --port COM5
```

1. Comece com um motor em `OUT1/OUT2` e as rodas suspensas. Confirme no monitor serial a linha `[MOTOR]` com os pares `26/27` e `14/25` e o nSLEEP em GPIO 33.
2. Com direção e ré em zero, suba a aceleração aos poucos. A 50%, espere cerca de 50% de duty em `IN1` e `IN3`, a 20 kHz (período de 50 µs), com `IN2` e `IN4` em nível baixo e `nSLEEP` em nível alto. Observe esses níveis nas entradas do módulo em relação ao GND comum.
3. Volte a zero e teste a ré. O PWM deve passar para `IN2` e `IN4`, com `IN1` e `IN3` em nível baixo. Ao apertar STOP ou perder a conexão, as quatro entradas e `nSLEEP` devem voltar a nível baixo.
4. Se o motor continuar parado, registre os sinais nas entradas e a tensão de VM durante o mesmo comando. Compare essas medições com a corrente na saída para verificar em qual ponto aparece a diferença.

## Tração integral fixa e assistência diferencial

O comando de propulsão é calculado por `throttle - reverse`, limitado ao intervalo de −100 a +100. A tração 4×4 é fixa. Com a direção centralizada, ambos os lados recebem o mesmo PWM. Um comando de direção negativo reduz o lado esquerdo e um positivo reduz o lado direito. O lado externo recebe todo o PWM solicitado. A mesma regra vale em marcha à frente e à ré. Quando o comando líquido de propulsão é zero, o driver entra em repouso.

A redução cresce linearmente de 0% a 50% conforme o módulo do comando de direção vai de 0 a 100. Por exemplo, com propulsão de 80% e direção de 60% à esquerda, o PWM fica em aproximadamente 56% à esquerda e 80% à direita. A resolução de 8 bits limita o menor ajuste possível. Esses percentuais descrevem o PWM aplicado. O limite está em `MAX_TURN_REDUCTION_PERCENT`, em `src/MotorController.cpp`. A polaridade de cada lado pode ser invertida por `LEFT_SIDE_INVERTED` ou `RIGHT_SIDE_INVERTED` após teste físico.

## PWM e sentido de rotação

As quatro entradas do DRV8833 utilizam PWM de 20 kHz e resolução de 8 bits. Para cada ponte:

- IN1 em PWM e IN2 em LOW: um sentido de rotação.
- IN1 em LOW e IN2 em PWM: sentido oposto.
- IN1 e IN2 em LOW: coast / fast decay.
- IN1 e IN2 em HIGH: brake / slow decay.

A polaridade física depende da orientação dos motores e da montagem. Antes de ligar os dois motores de um lado em paralelo, confira individualmente se ambos giram no mesmo sentido lógico com a mesma polaridade. Se um deles girar ao contrário, inverta os dois fios desse motor. Depois disso, conecte o par em paralelo. A inversão por software só pode ser aplicada ao lado inteiro, não a um motor individual já ligado em paralelo.

## Limites elétricos e térmicos — leitura obrigatória

O datasheet TI SLVSAR1E informa:

- Alimentação do motor (VM): **2,7 a 10,8 V** nas condições recomendadas.
- Corrente contínua RMS por ponte: até **1,5 A** nos encapsulamentos PWP/RTY e **500 mA** no encapsulamento PW, sob as condições especificadas.
- Corrente de pico por ponte: **2 A** conforme a tabela de características do produto; não deve ser tratada como corrente contínua.
- A dissipação térmica, a temperatura da placa, a tensão de alimentação e o layout alteram a capacidade prática do conjunto.

Como dois motores estão em paralelo em cada ponte, a corrente da ponte é a soma das correntes dos dois motores. Verifique a corrente de partida e, principalmente, a corrente de bloqueio (stall) de cada motor. A soma não pode exceder os limites do componente/módulo. Não presuma que um módulo breakout suporta a corrente máxima do CI sem verificar seu encapsulamento, cobre, dissipação e componentes.

O datasheet também mostra uma opção de ligar as duas pontes em paralelo para aumentar a capacidade de corrente. **Essa topologia não é utilizada no Motrix**, pois precisamos manter controle independente dos lados esquerdo e direito.

### Conexões auxiliares do DRV8833

Consulte o datasheet e a serigrafia da placa breakout utilizada. Em uma implementação discreta típica:

- AISEN e BISEN devem ir ao GND se o controle de corrente por resistor de sense não for utilizado.
- VM deve receber os 5 V regulados dos motores e desacoplamento local adequado.
- VINT e VCP exigem os capacitores indicados pela TI; muitos módulos já os incorporam.
- GND do driver e GND do ESP32 devem compartilhar referência elétrica.
- nFAULT é uma saída open-drain. O firmware atual não monitora esse sinal; não o conecte diretamente como se fosse uma saída push-pull.

Não replique conexões de pinos de um encapsulamento diretamente em outro: a numeração física depende do encapsulamento/módulo.

## Servo de direção MG90S

| Sinal | GPIO |
|---|---:|
| PWM do MG90S | 23 |

O firmware define centro em 90° e limites iniciais em 45°–135°. O PWM opera a 50 Hz; os pulsos calculados ficam aproximadamente entre 1.250 e 1.750 µs. Alimente o servo por uma fonte regulada externa adequada, com GND comum ao ESP32. Não alimente o servo pelo pino 3V3 do ESP32. Valide os limites mecanicamente com as rodas suspensas.

## Segurança

- nSLEEP inicia em LOW.
- O driver é habilitado somente quando há comando de movimento.
- Comando `stop`, desconexão WebSocket e timeout interrompem a propulsão e colocam o DRV8833 em SLEEP.
- O timeout de comandos é de 500 ms.
- Faça os primeiros testes com o veículo suspenso, sem carga e com baixa velocidade.

## Diagnóstico

- Monitor Serial: **115200 baud**.
- Navegador: ferramentas de desenvolvedor (F12), aba Console.
- Os logs de firmware incluem `[MOTOR]`, `[CONTROL]`, `[WS]` e `[SAFETY]`.
- Verifique com multímetro/osciloscópio a alimentação VM, a referência GND e os sinais nas quatro entradas do driver antes de conectar os motores.
