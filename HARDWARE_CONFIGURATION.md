# Motrix — configuração elétrica e mapeamento de GPIOs

Este documento descreve a ligação do ESP32 DevKit V1 à arquitetura atual do Motrix: **um DRV8833 para os quatro motores**, servo MG90S, sensor LDR e acionamento dos faróis. O guia visual de referência está em `docs/motrix_conexoes_eletricas_atualizado.pdf`.

## Mapeamento completo do ESP32 DevKit V1

| Componente | Sinal | GPIO | Destino / observação |
|---|---|---:|---|
| DRV8833 — Ponte A | AIN1 | 26 | Par de motores dianteiros em paralelo |
| DRV8833 — Ponte A | AIN2 | 27 | Par de motores dianteiros em paralelo |
| DRV8833 — Ponte B | BIN1 | 16 | Par de motores traseiros em paralelo |
| DRV8833 — Ponte B | BIN2 | 17 | Par de motores traseiros em paralelo |
| DRV8833 | nSLEEP | 33 | Habilitação comum do driver |
| Servo MG90S | Sinal PWM | 23 | Alimentação externa; GND comum |
| Faróis | Gate/entrada do estágio de potência | 22 | Saída lógica ativa em HIGH |
| LDR individual | Leitura analógica | 34 | ADC1, somente entrada |

Os GPIOs 14, 18, 19, 25 e 32 deixaram de ser utilizados pela propulsão nesta revisão. Não os conecte ao driver por causa de esquemas antigos.

## Ligação dos motores ao DRV8833

- Ponte A: conecte AOUT1/AOUT2 ao par de motores dianteiros ligados em paralelo.
- Ponte B: conecte BOUT1/BOUT2 ao par de motores traseiros ligados em paralelo.
- Cada motor do mesmo eixo deve apresentar o mesmo sentido de rotação quando testado isoladamente com a mesma polaridade. Se necessário, inverta os fios de um motor antes de unir o par em paralelo.
- nSLEEP do driver: GPIO 33.
- GND do driver: GND comum com o ESP32 e as demais fontes, respeitando a topologia de retorno de corrente.

Os nomes AOUT/BOUT e a posição dos terminais variam conforme a placa breakout. Confira a serigrafia e o datasheet do módulo real; não deduza a posição física dos pinos pelo número do encapsulamento do CI.

## Alimentação e capacidade de corrente

A alimentação VM recomendada no datasheet do DRV8833 é de 2,7 a 10,8 V. A corrente dos dois motores em paralelo soma-se na ponte correspondente. Meça ou obtenha a corrente de partida e de bloqueio dos motores e confirme que a soma por eixo está dentro da capacidade do CI e da placa breakout, incluindo a dissipação térmica.

Não alimente motores, servo ou faróis pelos GPIOs do ESP32. Use fontes e estágios de potência dimensionados para as cargas. Una os GNDs conforme o projeto elétrico para manter referência comum dos sinais, sem fazer a corrente dos motores circular pelas trilhas de sinal do ESP32.

## Servo MG90S

- GPIO 23: fio de sinal do servo.
- Alimentação positiva: fonte regulada externa compatível com o servo.
- GND: referência comum entre fonte e ESP32.
- Não alimentar o servo pelo pino 3V3 do ESP32.
- O firmware inicia no centro lógico de 90° e limita a direção a 45°–135° (aproximadamente 1.250–1.750 µs).

A fonte deve suportar os picos de corrente do servo sem provocar queda de tensão ou reinicialização do ESP32. Respeite a especificação do MG90S utilizado.

## LDR individual

O GPIO 34 recebe a tensão do ponto central de um divisor resistivo:

1. Conecte uma extremidade do LDR ao 3V3 do ESP32.
2. Conecte a outra extremidade ao nó de leitura.
3. Conecte um resistor de 10 kΩ entre o nó de leitura e GND.
4. Conecte o nó de leitura ao GPIO 34.

Com essa orientação, a leitura ADC tende a ser maior com mais luz e menor no escuro. O GPIO 34 não possui pull-up/pull-down interno utilizável; o divisor externo é necessário.

O firmware usa ADC de 12 bits e média de oito leituras:
- Abaixo de 1800: considera escuro e liga os faróis.
- Acima de 2050: considera claro e libera o controle manual.
- Entre os limites: mantém o estado anterior (histerese).

Os valores são parâmetros iniciais de firmware, não níveis universais de lux. A calibração depende do LDR, resistor, montagem e iluminação do ambiente.

## Faróis

O GPIO 22 é uma saída lógica para comandar um estágio de potência (por exemplo, MOSFET adequado ao tipo e à corrente dos LEDs). Não conecte os faróis diretamente ao GPIO.

- Ambiente escuro: faróis obrigatoriamente ligados.
- Ambiente claro: o usuário pode ligar ou desligar manualmente.
- O comando manual de desligar não sobrepõe a detecção de escuro.

Dimensione MOSFET, resistores de gate, alimentação e dissipação conforme a tensão e corrente reais dos faróis.

## Inspeção antes de energizar

- [ ] Confirmar a identificação AIN/AOUT e BIN/BOUT no módulo real.
- [ ] Confirmar polaridade e sentido dos quatro motores individualmente antes de ligá-los em paralelo.
- [ ] Verificar a corrente de bloqueio somada de cada par de motores.
- [ ] Confirmar tensão VM dentro de 2,7–10,8 V e capacidade da fonte.
- [ ] Confirmar GND comum e caminhos de retorno de corrente.
- [ ] Confirmar alimentação externa do servo e dos faróis.
- [ ] Fazer o primeiro teste com o veículo suspenso e velocidade reduzida.
