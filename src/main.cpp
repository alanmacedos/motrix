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

namespace
{
    constexpr char WIFI_SSID[] = "MOTRIX_RC01";
    constexpr char WIFI_PASSWORD[] = "motrix123";
    constexpr char MOTRIX_HOSTNAME[] = "motrix.com";
    constexpr uint16_t DNS_PORT = 53;
    constexpr uint32_t COMMAND_TIMEOUT_MS = 500;
    constexpr uint32_t STATUS_INTERVAL_MS = 500;

    const IPAddress ACCESS_POINT_IP(192, 168, 4, 1);
    const IPAddress ACCESS_POINT_MASK(255, 255, 255, 0);

    WebServer server(80);
    WebSocketsServer webSocket(81);
    DNSServer dnsServer;
    MotorController motorController;
    ServoController servoController;
    LightingController lightingController;

    ControlState currentControl;
    uint32_t lastCommandTime = 0;
    uint32_t lastStatusTime = 0;
    bool hasReceivedCommand = false;
    bool timeoutActive = true;
    int lastLoggedSteering = 999;

    void sendStatus(uint8_t clientNumber)
    {
        JsonDocument response;
        response["type"] = "status";
        response["connected"] = true;
        response["lightsOn"] = lightingController.isOn();
        response["dark"] = lightingController.isDark();
        response["ldr"] = lightingController.getRawReading();
        response["steering"] = currentControl.steering;
        response["traction"] = currentControl.traction;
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
            Serial.printf("[WS] Client %u disconnected; centering steering\n", clientNumber);
            motorController.stop();
            servoController.center();
            hasReceivedCommand = false;
            timeoutActive = true;
            currentControl.throttle = 0;
            currentControl.reverse = 0;
            currentControl.steering = 0;
            break;

        case WStype_CONNECTED:
            Serial.printf("[WS] Client %u connected\n", clientNumber);
            motorController.stop();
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
                currentControl.throttle = 0;
                currentControl.reverse = 0;
                currentControl.steering = 0;
                motorController.stop();
                servoController.center();
                Serial.println("[CONTROL] Emergency stop received; steering centered.");
                hasReceivedCommand = false;
                timeoutActive = true;
                sendAck(clientNumber, "Emergency stop applied");
                break;
            }
            if (strcmp(messageType, "control") != 0)
            {
                sendAck(clientNumber, "Unknown message type");
                break;
            }

            if (!doc["steering"].is<int>() ||
                !doc["throttle"].is<int>() ||
                !doc["reverse"].is<int>() ||
                !doc["traction"].is<const char *>() ||
                !doc["lights"].is<bool>())
            {
                sendAck(clientNumber, "Missing or invalid control fields");
                break;
            }

            const int steering = doc["steering"].as<int>();
            const int throttle = doc["throttle"].as<int>();
            const int reverse = doc["reverse"].as<int>();
            const char *traction = doc["traction"].as<const char *>();

            if (steering < -100 || steering > 100 ||
                throttle < 0 || throttle > 100 ||
                reverse < 0 || reverse > 100)
            {
                sendAck(clientNumber, "Control value out of range");
                break;
            }

            if (strcmp(traction, "4x4") != 0 &&
                strcmp(traction, "fwd") != 0 &&
                strcmp(traction, "rwd") != 0)
            {
                sendAck(clientNumber, "Invalid traction mode");
                break;
            }

            currentControl.steering = steering;
            currentControl.throttle = throttle;
            currentControl.reverse = reverse;
            currentControl.lights = doc["lights"].as<bool>();
            strncpy(currentControl.traction, traction, sizeof(currentControl.traction) - 1);
            currentControl.traction[sizeof(currentControl.traction) - 1] = '\0';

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

    if (hasReceivedCommand &&
        millis() - lastCommandTime > COMMAND_TIMEOUT_MS &&
        !timeoutActive)
    {
        timeoutActive = true;
        hasReceivedCommand = false;
        currentControl.throttle = 0;
        currentControl.reverse = 0;
        currentControl.steering = 0;
        motorController.stop();
        servoController.center();
        Serial.println("[SAFETY] Command timeout: propulsion stopped and steering centered.");
    }

    if (millis() - lastStatusTime >= STATUS_INTERVAL_MS)
    {
        lastStatusTime = millis();
        sendStatus(255);
    }
}
