<div align="center">
  <img src="data/images/logo-motrix.png" alt="Motrix" width="360">

  <h1>Motrix RC-01</h1>
  <p><strong>Uma plataforma robótica móvel, conectada e controlada em tempo real.</strong></p>
  <p>
    <img src="https://img.shields.io/badge/Platform-ESP32-323330?logo=espressif" alt="ESP32">
    <img src="https://img.shields.io/badge/Firmware-Arduino%20%7C%20PlatformIO-00979D?logo=arduino" alt="Arduino PlatformIO">
    <img src="https://img.shields.io/badge/Interface-Web%20%2B%20PWA-5A5A5A" alt="Web PWA">
    <img src="https://img.shields.io/badge/Connectivity-Wi--Fi%20%7C%20WebSocket-2563EB" alt="Wi-Fi WebSocket">
  </p>
</div>

---

O **Motrix** é um veículo robótico de controle remoto desenvolvido em torno do ESP32, que combina eletrônica embarcada, firmware modular e uma interface web responsiva em uma única plataforma. Mais do que um carrinho controlado pelo celular, o projeto é uma base experimental para explorar robótica móvel, sistemas ciberfísicos, comunicação sem fio e integração entre hardware e software.

A arquitetura foi pensada para oferecer uma experiência de pilotagem acessível sem abrir mão de recursos técnicos importantes: controle de propulsão por eixos, esterçamento mecânico por servo, iluminação automática por sensor de luminosidade, modos de direção por toque ou inclinação do dispositivo e mecanismos de segurança para interromper o movimento quando a comunicação é perdida.

## O que o Motrix oferece

- **Pilotagem pelo navegador:** painel web responsivo, sem aplicativo proprietário obrigatório.
- **Conexão local Wi-Fi:** o ESP32 cria seu próprio ponto de acesso, permitindo operar sem depender de roteador ou internet.
- **Comunicação em tempo real:** comandos e telemetria trafegam por WebSocket.
- **Propulsão 4×4 por eixos:** um DRV8833 controla os dois motores dianteiros por uma ponte H e os dois traseiros pela outra; os motores de cada eixo trabalham em paralelo.
- **Modos de tração:** seleção entre 4×4, dianteira e traseira.
- **Direção mecânica:** servo MG90S com limites de curso configurados no firmware.
- **Direção por inclinação:** possibilidade de controlar o esterçamento pelo sensor de orientação do celular, quando suportado pelo navegador.
- **Iluminação inteligente:** leitura de LDR com histerese e comando de faróis por estágio externo de potência.
- **Fail-safe:** parada por comando de emergência, perda de conexão ou timeout de comandos.
- **Interface instalável:** estrutura PWA com manifesto e Service Worker, sujeita às políticas de segurança do navegador.

## Arquitetura do sistema

```text
Celular / Navegador
        │
        │ Wi-Fi local + WebSocket
        ▼
ESP32 DevKit V1
  ├── MotorController ── 1 × DRV8833
  │                       ├── Ponte A → 2 motores dianteiros em paralelo
  │                       └── Ponte B → 2 motores traseiros em paralelo
  ├── ServoController ─── MG90S (direção)
  ├── LightingController ─ LDR + estágio de potência dos faróis
  └── Segurança ───────── timeout, desconexão e parada de emergência
```

O firmware separa as responsabilidades em módulos para facilitar manutenção e evolução. A interface é armazenada no LittleFS do ESP32 e servida localmente pelo próprio veículo.

## Hardware principal

| Subsistema | Componente / configuração |
|---|---|
| Unidade de controle | ESP32 DevKit V1 |
| Driver de propulsão | 1 × DRV8833 |
| Motores | 4 motores DC, dois em paralelo por eixo |
| Direção | Servo MG90S |
| Sensor de luminosidade | LDR em divisor resistivo |
| Iluminação | Faróis acionados por estágio externo de potência |
| Interface | Navegador mobile/desktop e estrutura PWA |

> **Atenção elétrica:** a corrente de cada ponte é a soma das correntes dos dois motores conectados em paralelo. Antes de energizar, verifique a corrente de partida e de bloqueio dos motores, os limites do encapsulamento/módulo DRV8833, a alimentação e a dissipação térmica. Consulte `MOTOR_CONFIGURATION.md` e o datasheet.

## Organização do projeto

```text
motrix/
├── data/
│   ├── images/                 # Logo, ícones e identidade visual
│   ├── index.html              # Estrutura do painel
│   ├── main.js                 # Controles e comunicação WebSocket
│   ├── style.css               # Interface responsiva
│   ├── manifest.webmanifest    # Metadados da PWA
│   └── service-worker.js       # Cache dos recursos estáticos
├── docs/
│   └── motrix_conexoes_eletricas_atualizado.pdf
├── src/
│   ├── ControlState.h
│   ├── MotorController.cpp/.h
│   ├── ServoController.cpp/.h
│   ├── LightingController.cpp/.h
│   ├── PwmCompat.h
│   └── main.cpp
├── HARDWARE_CONFIGURATION.md
├── MOTOR_CONFIGURATION.md
├── NETWORK_AND_CONTROL.md
├── SERVO_DIAGNOSTICS.md
├── platformio.ini
└── README.md
```

## Requisitos de desenvolvimento

- Visual Studio Code com PlatformIO IDE, ou PlatformIO Core.
- ESP32 DevKit V1.
- Cabo USB de dados.
- Drivers, motores e fontes compatíveis com a configuração elétrica documentada.

Dependências principais gerenciadas pelo PlatformIO:

- `espressif32@7.1.3`
- Arduino Framework
- ArduinoJson 7
- WebSockets 2.7.3

## Compilar e gravar

Execute os comandos na raiz do projeto:

```bash
# Compilar o firmware
pio run

# Gravar o firmware no ESP32
pio run --target upload

# Gravar os arquivos da interface no LittleFS
pio run --target uploadfs
```

A porta serial de upload está configurada em `platformio.ini` e pode ser ajustada para o computador utilizado.

O Monitor Serial do firmware opera a **115200 baud**.

## Conectar e pilotar

1. Ligue o Motrix.
2. No celular ou computador, conecte-se à rede Wi-Fi `MOTRIX_RC01` (senha padrão configurada no firmware: `motrix123`).
3. Abra `http://motrix.com`. Se o redirecionamento local não funcionar, acesse `http://192.168.4.1`.
4. Aguarde o indicador de conexão e utilize os controles de direção, aceleração, ré e tração.

O ponto de acesso é local e não fornece internet. O DNS wildcard apenas direciona os nomes consultados para o ESP32 enquanto o dispositivo estiver conectado à rede Motrix.

## Segurança e validação

- A parada de emergência interrompe a propulsão e centraliza a direção.
- O firmware interrompe a propulsão ao detectar desconexão WebSocket ou ausência de comandos válidos por 500 ms.
- Faça a primeira energização com o veículo suspenso e os controles em neutro.
- Confira sentido de rotação, corrente, temperatura dos drivers, alimentação do servo e estabilidade do ESP32 antes de testar no chão.
- A direção por inclinação depende do suporte do navegador à API `DeviceOrientationEvent`. Alguns navegadores exigem contexto HTTPS seguro; o ponto de acesso local HTTP não fornece, por si só, certificado confiável.

## Documentação técnica

- [`MOTOR_CONFIGURATION.md`](MOTOR_CONFIGURATION.md) — arquitetura do DRV8833, modos de tração, PWM, limites elétricos e direção.
- [`HARDWARE_CONFIGURATION.md`](HARDWARE_CONFIGURATION.md) — GPIOs, ligações, alimentação e checklist de montagem.
- [`NETWORK_AND_CONTROL.md`](NETWORK_AND_CONTROL.md) — rede local, DNS, protocolo WebSocket e fail-safe.
- [`SERVO_DIAGNOSTICS.md`](SERVO_DIAGNOSTICS.md) — parâmetros e diagnóstico do MG90S.
- [`docs/motrix_conexoes_eletricas_atualizado.pdf`](docs/motrix_conexoes_eletricas_atualizado.pdf) — guia visual de conexões elétricas.
- Datasheet TI DRV8833: `docs/references/DRV8833.pdf`.

## Possibilidades de evolução

A estrutura modular permite ampliar o Motrix com telemetria adicional, monitoramento de falhas do driver, sensores de distância, odometria, modos autônomos, registro de dados e novos recursos de assistência à pilotagem. A plataforma também pode servir como laboratório para estudos de controle embarcado, interfaces IoT e integração de sensores e atuadores.

---

<div align="center">
  <strong>MOTRIX</strong><br>
  <sub>Explorando a integração entre mobilidade, eletrônica e software.</sub>
</div>
