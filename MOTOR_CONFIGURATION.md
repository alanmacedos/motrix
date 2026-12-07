# Motrix — configuração de propulsão e direção

## Arquitetura de propulsão

O Motrix utiliza **um único módulo DRV8833** para comandar os quatro motores DC. O circuito integrado possui duas pontes H independentes:

- **Ponte A (AIN1/AIN2):** os dois motores do eixo dianteiro, ligados em paralelo.
- **Ponte B (BIN1/BIN2):** os dois motores do eixo traseiro, ligados em paralelo.

Cada par de motores recebe o mesmo sinal de velocidade e sentido. Não existe controle independente dos lados esquerdo e direito. O esterçamento é realizado mecanicamente pelo servo MG90S.

| DRV8833 | Entradas | GPIO ESP32 | Carga conectada |
|---|---|---:|---|
| Ponte A | AIN1 / AIN2 | 26 / 27 | Dois motores dianteiros em paralelo |
| Ponte B | BIN1 / BIN2 | 16 / 17 | Dois motores traseiros em paralelo |
| Controle | nSLEEP | 33 | Habilitação comum do DRV8833 |

O pino nSLEEP habilita ou coloca o circuito integrado inteiro em baixo consumo. Como há apenas um driver, os dois eixos compartilham essa habilitação. Quando apenas um eixo é selecionado, a ponte do outro eixo permanece em 0/0 (coast).

## Modos de tração

| Modo | Ponte A — dianteira | Ponte B — traseira |
|---|---|---|
| `4x4` | Ativa | Ativa |
| `fwd` | Ativa | Coast |
| `rwd` | Coast | Ativa |

O comando de propulsão é calculado por `throttle - reverse`, limitado a -100..100. Valores positivos movimentam o veículo para frente; valores negativos comandam a ré. A direção não é misturada à velocidade dos motores: `steering` atua no servo.

## PWM e sentido de rotação

As quatro entradas do DRV8833 utilizam PWM de 20 kHz e resolução de 8 bits. Para cada ponte:

- IN1 em PWM e IN2 em LOW: um sentido de rotação.
- IN1 em LOW e IN2 em PWM: sentido oposto.
- IN1 e IN2 em LOW: coast / fast decay.
- IN1 e IN2 em HIGH: brake / slow decay.

A polaridade física depende da orientação dos motores e da montagem. Antes de ligar os dois motores de um eixo em paralelo, confira individualmente se ambos giram no mesmo sentido lógico com a mesma polaridade. Se um deles girar ao contrário, inverta os dois fios desse motor. Depois disso, conecte o par em paralelo. A inversão por software só pode ser aplicada ao eixo inteiro, não a um motor individual já ligado em paralelo.

## Limites elétricos e térmicos — leitura obrigatória

O datasheet TI SLVSAR1E informa:

- Alimentação do motor (VM): **2,7 a 10,8 V** nas condições recomendadas.
- Corrente contínua RMS por ponte: até **1,5 A** nos encapsulamentos PWP/RTY e **500 mA** no encapsulamento PW, sob as condições especificadas.
- Corrente de pico por ponte: **2 A** conforme a tabela de características do produto; não deve ser tratada como corrente contínua.
- A dissipação térmica, a temperatura da placa, a tensão de alimentação e o layout alteram a capacidade prática do conjunto.

Como dois motores estão em paralelo em cada ponte, a corrente da ponte é a soma das correntes dos dois motores. Verifique a corrente de partida e, principalmente, a corrente de bloqueio (stall) de cada motor. A soma não pode exceder os limites do componente/módulo. Não presuma que um módulo breakout suporta a corrente máxima do CI sem verificar seu encapsulamento, cobre, dissipação e componentes.

O datasheet também mostra uma opção de ligar as duas pontes em paralelo para aumentar a capacidade de corrente. **Essa topologia não é utilizada no Motrix**, pois precisamos manter controle independente dos eixos dianteiro e traseiro.

### Conexões auxiliares do DRV8833

Consulte o datasheet e a serigrafia da placa breakout utilizada. Em uma implementação discreta típica:

- AISEN e BISEN devem ir ao GND se o controle de corrente por resistor de sense não for utilizado.
- VM deve receber a alimentação dos motores e desacoplamento local adequado.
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
- O driver é habilitado somente quando o modo de tração selecionado solicita movimento.
- Comando `stop`, desconexão WebSocket e timeout interrompem a propulsão e colocam o DRV8833 em SLEEP.
- O timeout de comandos é de 500 ms.
- Faça os primeiros testes com o veículo suspenso, sem carga e com baixa velocidade.

## Diagnóstico

- Monitor Serial: **115200 baud**.
- Navegador: ferramentas de desenvolvedor (F12), aba Console.
- Os logs de firmware incluem `[MOTOR]`, `[CONTROL]`, `[WS]` e `[SAFETY]`.
- Verifique com multímetro/osciloscópio a alimentação VM, a referência GND e os sinais nas quatro entradas do driver antes de conectar os motores.
