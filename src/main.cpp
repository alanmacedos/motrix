#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <cstring>

#include "ControlState.h"
#include "MotorController.h"
#include "ServoController.h"
#include "LightingController.h"
#include "BatteryController.h"

namespace
{
    constexpr char WIFI_SSID[] = "MOTRIX_RC01";
    constexpr char WIFI_PASSWORD[] = "motrix123";
    constexpr char MOTRIX_HOSTNAME[] = "motrix.com";
    constexpr uint16_t DNS_PORT = 53;
    constexpr uint32_t COMMAND_TIMEOUT_MS = 500;
    constexpr uint32_t STATUS_INTERVAL_MS = 500;
    constexpr int NO_PROPULSION_CLIENT = -1;

    const IPAddress ACCESS_POINT_IP(192, 168, 4, 1);
    const IPAddress ACCESS_POINT_MASK(255, 255, 255, 0);

    WebServer server(80);
    WebSocketsServer webSocket(81);
    DNSServer dnsServer;
    MotorController motorController;
    ServoController servoController;
    LightingController lightingController;
    BatteryController batteryController;

    ControlState currentControl;
    uint32_t lastCommandTime = 0;
    uint32_t lastStatusTime = 0;
    bool hasReceivedCommand = false;
    bool timeoutActive = true;
    int propulsionClient = NO_PROPULSION_CLIENT;
    int lastLoggedSteering = 999;

    void stopMotion()
    {
        currentControl.throttle = 0;
        currentControl.reverse = 0;
        currentControl.steering = 0;
        motorController.stop();
        servoController.center();
        hasReceivedCommand = false;
        timeoutActive = true;
        propulsionClient = NO_PROPULSION_CLIENT;
    }

    void sendStatus(uint8_t clientNumber)
    {
        JsonDocument response;
        response["type"] = "status";
        response["connected"] = true;
        response["lightsOn"] = lightingController.isOn();
        response["dark"] = lightingController.isDark();
        response["ldr"] = lightingController.getRawReading();
        response["steering"] = currentControl.steering;
        response["traction"] = "4x4";
        response["batteryAvailable"] = batteryController.isAvailable();
        if (batteryController.isAvailable())
        {
            response["batteryVoltage"] = batteryController.getVoltage();
            response["batteryPercent"] = batteryController.getPercent();
            response["batteryLow"] = batteryController.isLow();
        }
        response["servoInitialized"] = servoController.isInitialized();
        response["servoAngle"] = servoController.getLastAngle();
        response["servoPulseUs"] = servoController.getLastPulseUs();

        String payload;
        serializeJson(response, payload);
        if (clientNumber == 255)
            webSocket.broadcastTXT(payload);
        else
            webSocket.sendTXT(clientNumber, payload);
    }

    void sendAck(uint8_t clientNumber, const char *message)
    {
        JsonDocument response;
        response["type"] = "ack";
        response["message"] = message;
        response["steering"] = currentControl.steering;
        response["servoInitialized"] = servoController.isInitialized();
        response["servoAngle"] = servoController.getLastAngle();
        response["servoPulseUs"] = servoController.getLastPulseUs();
        String payload;
        serializeJson(response, payload);
        webSocket.sendTXT(clientNumber, payload);
    }

    void serveIndex()
    {
        File file = LittleFS.open("/index.html", "r");
        if (!file)
        {
            server.send(404, "text/plain; charset=utf-8", "Motrix interface not found");
            return;
        }
        server.streamFile(file, "text/html");
        file.close();
    }

    void webSocketEvent(byte clientNumber, WStype_t type, uint8_t *payload, size_t length)
    {
        switch (type)
        {
        case WStype_DISCONNECTED:
            if (propulsionClient != NO_PROPULSION_CLIENT && propulsionClient != clientNumber)
                break;

            Serial.printf("[WS] Client %u disconnected; centering steering\n", clientNumber);
            stopMotion();
            break;

        case WStype_CONNECTED:
            Serial.printf("[WS] Client %u connected\n", clientNumber);
            sendStatus(clientNumber);
            break;

        case WStype_TEXT:
        {
            JsonDocument doc;
            const DeserializationError error = deserializeJson(doc, payload, length);
            if (error)
            {
                sendAck(clientNumber, "Invalid JSON");
                break;
            }

            const char *messageType = doc["type"] | "";
            if (strcmp(messageType, "stop") == 0)
            {
                stopMotion();
                Serial.println("[CONTROL] Emergency stop received; steering centered.");
                sendAck(clientNumber, "Emergency stop applied");
                break;
            }
            if (strcmp(messageType, "control") != 0)
            {
                sendAck(clientNumber, "Unknown message type");
                break;
            }

            if (propulsionClient != NO_PROPULSION_CLIENT && propulsionClient != clientNumber)
                break;

            if (!doc["steering"].is<int>() ||
                !doc["throttle"].is<int>() ||
                !doc["reverse"].is<int>() ||
                !doc["lights"].is<bool>())
            {
                sendAck(clientNumber, "Missing or invalid control fields");
                break;
            }

            const int steering = doc["steering"].as<int>();
            const int throttle = doc["throttle"].as<int>();
            const int reverse = doc["reverse"].as<int>();

            if (steering < -100 || steering > 100 ||
                throttle < 0 || throttle > 100 ||
                reverse < 0 || reverse > 100)
            {
                sendAck(clientNumber, "Control value out of range");
                break;
            }

            // Idle clients must not overwrite motion from the active controller.
            propulsionClient = throttle != reverse ? clientNumber : NO_PROPULSION_CLIENT;
            currentControl.steering = steering;
            currentControl.throttle = throttle;
            currentControl.reverse = reverse;
            currentControl.lights = doc["lights"].as<bool>();

            motorController.update(currentControl);
            servoController.setSteering(currentControl.steering);

            if (currentControl.steering != lastLoggedSteering)
            {
                Serial.printf("[CONTROL] steering=%d%% -> servo angle=%d deg, pulse=%u us, initialized=%s\n",
                              currentControl.steering,
                              servoController.getLastAngle(),
                              servoController.getLastPulseUs(),
                              servoController.isInitialized() ? "yes" : "no");
                lastLoggedSteering = currentControl.steering;
            }

            lastCommandTime = millis();
            hasReceivedCommand = true;
            timeoutActive = false;

            lightingController.update(currentControl.lights);
            sendAck(clientNumber, "Control applied");
            break;
        }

        default:
            break;
        }
    }
}

void setup()
{
    Serial.begin(9600);
    delay(300);
    Serial.println("\n[MOTRIX] Booting firmware...");

    if (!motorController.begin())
    {
        Serial.println("Fatal: motor controller initialization failed.");
        while (true) delay(1000);
    }

    if (!servoController.begin())
    {
        Serial.println("Fatal: servo controller initialization failed.");
        motorController.stop();
        while (true) delay(1000);
    }

    if (!lightingController.begin())
    {
        Serial.println("Fatal: lighting controller initialization failed.");
        motorController.stop();
        servoController.center();
        while (true) delay(1000);
    }

    batteryController.begin();

    if (!LittleFS.begin(true))
    {
        Serial.println("LittleFS initialization failed.");
        motorController.stop();
        servoController.center();
        return;
    }

    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(ACCESS_POINT_IP, ACCESS_POINT_IP, ACCESS_POINT_MASK);

    if (!WiFi.softAP(WIFI_SSID, WIFI_PASSWORD))
    {
        Serial.println("Failed to start Motrix access point.");
        motorController.stop();
        return;
    }

    dnsServer.start(DNS_PORT, "*", ACCESS_POINT_IP);

    server.on("/", HTTP_GET, serveIndex);
    server.onNotFound(serveIndex);
    server.serveStatic("/", LittleFS, "/");
    server.begin();

    webSocket.begin();
    webSocket.onEvent(webSocketEvent);

    Serial.println("\n========== MOTRIX READY ==========");
    Serial.printf("Wi-Fi: %s\n", WIFI_SSID);
    Serial.printf("Password: %s\n", WIFI_PASSWORD);
    Serial.printf("Open: http://%s or http://%s\n", MOTRIX_HOSTNAME, ACCESS_POINT_IP.toString().c_str());
    Serial.println("Wildcard DNS and HTTP server started.");
    Serial.println("==================================");
}

void loop()
{
    dnsServer.processNextRequest();
    server.handleClient();
    webSocket.loop();

    lightingController.update(currentControl.lights);
    batteryController.update();

    if (hasReceivedCommand &&
        millis() - lastCommandTime > COMMAND_TIMEOUT_MS &&
        !timeoutActive)
    {
        stopMotion();
        Serial.println("[SAFETY] Command timeout: propulsion stopped and steering centered.");
    }

    if (millis() - lastStatusTime >= STATUS_INTERVAL_MS)
    {
        lastStatusTime = millis();
        sendStatus(255);
    }
}
