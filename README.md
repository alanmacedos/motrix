# Motrix

Firmware e interface web para o veículo remoto Motrix, baseado em ESP32 DevKit V1.

## Identidade visual e ícones

Os arquivos da pasta `data/images/` usam nomes que identificam diretamente sua finalidade:

- `logo-motrix.png`: logotipo completo, com o nome MOTRIX.
- `icon-motrix-512.png`: símbolo M em alta resolução; arquivo-base para gerar os demais tamanhos.
- `icon-motrix-192.png`: versão de 192 × 192 px usada pelo PWA e pelo atalho Apple.
- `favicon-motrix-32.png`: versão de 32 × 32 px usada como favicon do navegador.

Os três ícones do símbolo M são derivados da mesma imagem-base para manter a identidade visual consistente. O fundo do símbolo é transparente.

## Ambiente

- PlatformIO
- Plataforma `espressif32@7.1.3`
- Arduino Framework
- ArduinoJson 7
- WebSockets 2.7.3
- LittleFS

## Compilação

No diretório do projeto:

```bash
pio run
```

Para gravar o firmware:

```bash
pio run --target upload
```

Para gravar os arquivos da interface no LittleFS:

```bash
pio run --target uploadfs
```

A porta serial pode ser ajustada em `platformio.ini` conforme o computador utilizado.

## Rede

Conecte-se ao Wi-Fi `MOTRIX_RC01` (senha `motrix123`) e abra `http://motrix.com`. Se a resolução local não ocorrer no dispositivo, use `http://192.168.4.1`.

O ponto de acesso não fornece acesso à internet. O DNS wildcard apenas resolve os nomes para o IP local do Motrix.

## Documentação

- `MOTOR_CONFIGURATION.md`: motores, modos de tração e servo.
- `HARDWARE_CONFIGURATION.md`: mapeamento GPIO e ligações de LDR/faróis/servo.
- `NETWORK_AND_CONTROL.md`: DNS, WebSocket, segurança e limitações dos sensores do navegador.
- `docs/motrix_conexoes_eletricas_atualizado.pdf`: guia de conexões elétricas atualizado.

## Observações antes do primeiro acionamento

A implementação foi preparada para compilação e posterior validação física. Antes de energizar, conferir as fontes, o GND comum, a polaridade e a capacidade de corrente dos drivers, servo e faróis. O servo e os limites do LDR precisam de calibração no conjunto mecânico/óptico real.

O controle por inclinação depende do suporte do navegador a `DeviceOrientationEvent`. Alguns navegadores exigem contexto HTTPS seguro para fornecer os sensores; o DNS local, por si só, não fornece HTTPS nem certificado confiável. Nesses navegadores, utilize o controle manual até disponibilizar uma origem segura compatível.
