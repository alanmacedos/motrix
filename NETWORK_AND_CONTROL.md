# Motrix — rede, interface e protocolo

## Wi-Fi e DNS local

O ESP32 cria o ponto de acesso:
- SSID: `MOTRIX_RC01`
- Senha: `motrix123`
- IP: `192.168.4.1`

O servidor DNS responde consultas DNS com o IP local do ESP32 (DNS wildcard). Assim, enquanto o celular estiver conectado ao ponto de acesso Motrix, o endereço `http://motrix.com` pode ser usado para abrir a interface. O acesso direto `http://192.168.4.1` permanece disponível como alternativa.

O domínio não é registrado nem publicado na internet: a resolução é local ao ponto de acesso Motrix. O DNS wildcard faz qualquer nome consultado apontar para o ESP32 enquanto o dispositivo estiver nessa rede.

## WebSocket

A interface utiliza WebSocket na porta 81 e constrói o endereço a partir do hostname usado para abrir a página.

Comando `control`:

```json
{
  "type": "control",
  "steering": 0,
  "throttle": 0,
  "reverse": 0,
  "lights": false
}
```

- `steering` aceita inteiros de −100 a +100 e atua no servo. O painel envia −100, −50, 0, +50 ou +100.
- `throttle`: 0 a 100.
- `reverse`: 0 a 100.
- `lights`: solicitação manual dos faróis.

Comando `stop` interrompe a propulsão e centraliza o servo.

O firmware envia respostas `ack` e mensagens periódicas `status`, que incluem o estado dos faróis, a detecção de escuro, a leitura ADC do LDR e a tração fixa (`traction: "4x4"`). O firmware ignora o campo `traction` recebido de clientes antigos. Para diagnóstico da direção, também informa `servoInitialized`, `servoAngle` e `servoPulseUs`, que representam a inicialização do PWM, o ângulo lógico calculado e a largura de pulso calculada.

A telemetria `status` também inclui `batteryAvailable` (booleano). Quando disponível, envia `batteryVoltage` (volts), `batteryPercent` (0–100, estimado) e `batteryLow` (true em 20% ou menos). A bateria é amostrada a cada 2 s; o status continua sendo transmitido a cada 500 ms. A interface indica ausência de leitura quando indisponível ou desconectada.

## Segurança de comunicação e orientação do celular

O firmware interrompe os motores após 500 ms sem comandos válidos ou quando o cliente que controla a propulsão desconecta. Enquanto esse cliente solicita movimento, comandos de controle de outros clientes são ignorados. Qualquer cliente pode enviar `stop`. A interface também zera os controles de propulsão quando perde foco ou fica oculta.

O controle por inclinação usa a API `DeviceOrientationEvent` do navegador, com permissão quando exigida, calibração do centro e zona morta de ±2,5°. Fora dessa zona, o painel aplica 50% no sentido da inclinação e passa a 100% a partir de 15° em relação ao centro. A disponibilidade do sensor depende do navegador e da política de contexto seguro. Navegadores modernos podem bloquear sensores de orientação em páginas HTTP servidas por IP ou por domínio local. DNS não fornece HTTPS nem um certificado confiável. Nessa situação, a direção manual continua disponível; para habilitar inclinação de forma consistente nos navegadores que exigem contexto seguro será necessário disponibilizar a interface em origem HTTPS confiável ou utilizar uma aplicação nativa/ambiente de origem confiável.

## PWA

O manifesto e o Service Worker armazenam os arquivos estáticos da interface. A instalação e o Service Worker dependem das regras de segurança do navegador; o modo HTTP local pode limitar esses recursos. O controle WebSocket é local e não depende da instalação PWA.

## Logs de diagnóstico

O Monitor Serial opera a 9600 baud. No navegador, abrir as ferramentas de desenvolvedor (F12) e consultar a aba Console. Os prefixos `[MOTRIX][TX]` e `[MOTRIX][RX]` identificam comandos enviados e respostas recebidas.
