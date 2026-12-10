# Motrix — configuração elétrica e mapeamento de GPIOs

O ESP32 DevKit V1 controla quatro motores com **um DRV8833**, além do servo MG90S, do monitor de bateria e dos faróis com sensor LDR. O [guia de conexões elétricas](docs/motrix_electrical_connections.pdf) reúne as ligações para consulta durante a montagem. Para as entradas do DRV8833, siga a tabela desta revisão.

## Mapeamento completo do ESP32 DevKit V1

| Componente | Sinal | GPIO | Destino / observação |
|---|---|---:|---|
| DRV8833 — Ponte A | AIN1 / IN1 | 26 | Par de motores esquerdos em paralelo |
| DRV8833 — Ponte A | AIN2 / IN2 | 27 | Par de motores esquerdos em paralelo |
| DRV8833 — Ponte B | BIN1 / IN3 | 14 | Par de motores direitos em paralelo |
| DRV8833 — Ponte B | BIN2 / IN4 | 25 | Par de motores direitos em paralelo |
| DRV8833 | nSLEEP | 33 | Habilitação comum do driver |
| Servo MG90S | Sinal PWM | 23 | Alimentação externa; GND comum |
| Faróis | Gate/entrada do estágio de potência | 22 | Saída lógica ativa em HIGH |
| LDR individual | Leitura analógica | 35 | ADC1, somente entrada |
| Bateria 2S | Leitura analógica | 34 | ADC1, divisor 100 kΩ / 10 kΩ |

O firmware define os pinos de propulsão em `src/MotorPins.h`. As quatro entradas PWM ficam juntas no conector lateral do ESP32.

## Ligação dos motores ao DRV8833

- Ponte A: conecte AOUT1/AOUT2 ao par de motores esquerdos ligados em paralelo.
- Ponte B: conecte BOUT1/BOUT2 ao par de motores direitos ligados em paralelo.
- Cada motor do mesmo lado deve apresentar o mesmo sentido de rotação quando testado isoladamente com a mesma polaridade. Se necessário, inverta os fios de um motor antes de unir o par em paralelo.
- GPIO 33 → nSLEEP. Se o módulo usa os rótulos `EEP` e `ULT`, confirme se correspondem a nSLEEP e nFAULT. Verifique a configuração de J1 (`en/sleep`) com a alimentação desligada antes de ligar o GPIO 33. O firmware precisa comandar nSLEEP em nível alto e baixo. Uma ligação que force o pino a 5 V precisa ser isolada do GPIO.
- GND do driver: GND comum com o ESP32 e as demais fontes, respeitando a topologia de retorno de corrente.

Os nomes AOUT/BOUT e a posição dos terminais variam conforme a placa breakout. Confira a serigrafia e o datasheet do módulo real; não deduza a posição física dos pinos pelo número do encapsulamento do CI.

## Alimentação e capacidade de corrente

Conecte a saída regulada de 5 V à entrada VM do módulo. Confirme a identificação da entrada caso apareça como `VCC` na placa. A faixa recomendada de VM no datasheet é de 2,7 a 10,8 V. Meça ou obtenha as correntes de partida e de bloqueio dos motores e confirme que a soma por lado está dentro da capacidade do CI e da placa breakout, incluindo a dissipação térmica.

Não alimente motores, servo ou faróis pelos GPIOs do ESP32. Use fontes e estágios de potência dimensionados para as cargas. Una os GNDs conforme o projeto elétrico para manter referência comum dos sinais, sem fazer a corrente dos motores circular pelas trilhas de sinal do ESP32.

## Servo MG90S

- GPIO 23: fio de sinal do servo.
- Alimentação positiva: fonte regulada externa compatível com o servo.
- GND: referência comum entre fonte e ESP32.
- Não alimentar o servo pelo pino 3V3 do ESP32.
- O firmware inicia no centro lógico de 90° e limita a direção a 45°–135° (aproximadamente 1.250–1.750 µs).

A fonte deve suportar os picos de corrente do servo sem provocar queda de tensão ou reinicialização do ESP32. Respeite a especificação do MG90S utilizado.

## LDR individual

O GPIO 35 recebe a tensão do ponto central de um divisor resistivo:

1. Conecte uma extremidade do LDR ao 3V3 do ESP32.
2. Conecte a outra extremidade ao nó de leitura.
3. Conecte um resistor de 10 kΩ entre o nó de leitura e GND.
4. Conecte o nó de leitura ao GPIO 35.

Com essa orientação, a leitura ADC tende a ser maior com mais luz e menor no escuro. O GPIO 35 não possui pull-up/pull-down interno utilizável; o divisor externo é necessário.

O firmware usa ADC de 12 bits e média de oito leituras:
- Abaixo de 1800: considera escuro e liga os faróis.
- Acima de 2050: considera claro e libera o controle manual.
- Entre os limites: mantém o estado anterior (histerese).

Os valores são parâmetros iniciais de firmware, não níveis universais de lux. A calibração depende do LDR, resistor, montagem e iluminação do ambiente.

## Monitoramento da bateria 2S

Com a alimentação desligada, conecte o positivo do pack ao resistor de 100 kΩ; a outra extremidade forma o nó ADC ligado ao GPIO 34. Conecte o resistor de 10 kΩ entre esse nó e o GND comum. Nunca ligue o positivo da bateria diretamente ao GPIO. A tensão máxima nominal no nó é 8,4/11 ≈ 0,764 V. O firmware usa atenuação de 0 dB para este pino e 10 amostras espaçadas em 5 ms, a cada 2 s, sem bloquear a comunicação.

A porcentagem estimada varia linearmente de 6,4 V (0%) a 8,4 V (100%); alerta em 20% ou menos. Compare a tensão informada com um multímetro e ajuste o fator, se necessário. A leitura não substitui proteção/BMS de células nem mede a carga real com precisão, especialmente sob carga. Um capacitor de 100 nF no nó ADC para GND pode ajudar na estabilização, caso aprovado pelo responsável elétrico.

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
- [ ] Confirmar 5 V regulados em VM, a capacidade da fonte e o controle de nSLEEP pelo GPIO 33.
- [ ] Confirmar GND comum e caminhos de retorno de corrente.
- [ ] Confirmar alimentação externa do servo e dos faróis.
- [ ] Conferir o divisor da bateria, o GND comum e a tensão no GPIO 34 antes da ligação.
- [ ] Fazer o primeiro teste com o veículo suspenso e velocidade reduzida.
