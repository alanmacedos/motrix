# Motrix — configuração elétrica complementar

Este documento complementa o guia de conexões dos dois DRV8833.

## Mapeamento completo do ESP32 DevKit V1

| Componente | Sinal | GPIO | Observação |
|---|---|---:|---|
| DRV8833 dianteiro | IN1 | 26 | Motor dianteiro esquerdo |
| DRV8833 dianteiro | IN2 | 27 | Motor dianteiro esquerdo |
| DRV8833 dianteiro | IN3 | 14 | Motor dianteiro direito |
| DRV8833 dianteiro | IN4 | 25 | Motor dianteiro direito |
| DRV8833 dianteiro | SLEEP | 33 | Habilitação do driver dianteiro |
| DRV8833 traseiro | IN1 | 16 | Motor traseiro esquerdo |
| DRV8833 traseiro | IN2 | 17 | Motor traseiro esquerdo |
| DRV8833 traseiro | IN3 | 18 | Motor traseiro direito |
| DRV8833 traseiro | IN4 | 19 | Motor traseiro direito |
| DRV8833 traseiro | SLEEP | 32 | Habilitação do driver traseiro |
| Servo MG90S | Sinal PWM | 23 | Alimentação externa; GND comum |
| Faróis | Gate/entrada do driver de potência | 22 | Saída lógica ativa em HIGH |
| LDR individual | Leitura analógica | 34 | ADC1, somente entrada |

Todos os GPIOs indicados para os novos componentes estavam livres no mapeamento de motores fornecido para esta revisão.

## Servo MG90S

- GPIO 23: fio de sinal do servo.
- Alimentação positiva: fonte regulada externa compatível com o servo.
- GND: referência comum entre fonte e ESP32.
- Não alimentar o servo pelo pino 3V3 do ESP32.
- O firmware inicia no centro lógico de 90° (pulso de aproximadamente 1.500 µs) e limita a direção a 45°–135° (pulsos aproximados de 1.250–1.750 µs).

A fonte deve suportar os picos de corrente do servo sem provocar queda de tensão ou reinicialização do ESP32. A tensão exata deve respeitar a especificação do MG90S utilizado.

## LDR individual

O GPIO 34 recebe a tensão do ponto central de um divisor resistivo:

1. Conectar uma extremidade do LDR ao 3V3 do ESP32.
2. Conectar a outra extremidade do LDR ao nó de leitura.
3. Conectar um resistor de 10 kΩ entre o nó de leitura e GND.
4. Conectar o nó de leitura ao GPIO 34.

Com essa orientação, a leitura ADC tende a ser maior com mais luz e menor no escuro. O GPIO 34 não possui pull-up/pull-down interno utilizável; o divisor externo é necessário.

O firmware usa ADC de 12 bits e média de oito leituras:
- Abaixo de 1800: considera escuro e liga os faróis.
- Acima de 2050: considera claro e libera o controle manual.
- Entre os limites: mantém o estado anterior (histerese).

Os valores são parâmetros iniciais de firmware, não níveis universais de lux. A calibração real depende do LDR, do resistor, da montagem e da iluminação do ambiente.

## Faróis

O GPIO 22 é uma saída lógica para comandar um estágio de potência (por exemplo, MOSFET adequado ao tipo e à corrente dos LEDs). Não conectar os faróis diretamente ao GPIO.

A lógica é:
- Ambiente escuro: faróis obrigatoriamente ligados.
- Ambiente claro: o usuário pode ligar ou desligar manualmente.
- O comando manual de desligar nunca sobrepõe a detecção de escuro.

Dimensionar MOSFET, resistores de gate, alimentação e dissipação conforme a tensão e corrente reais dos faróis. Compartilhar GND entre o circuito de potência e o ESP32, conforme o projeto elétrico.

## Alimentação e inspeção

O GND dos dois DRV8833, ESP32, fonte do servo e circuito de acionamento dos faróis deve ter referência comum, respeitando a topologia elétrica e as correntes de retorno. Não alimentar motores, servo ou faróis diretamente pelos GPIOs.

Antes de energizar, confirmar polaridade, tensão, corrente de partida dos motores, capacidade dos drivers e tensão de alimentação do servo.
