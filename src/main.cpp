#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <cstring>

#include "ControlState.h"
#include "MotorController.h"

// --------------------------------------------------
// ACCESS POINT
// --------------------------------------------------

const char *ssid = "MOTRIX_RC01";
const char *password = "motrix123";

// --------------------------------------------------
// SERVERS AND MOTOR CONTROLLER
// --------------------------------------------------

WebServer server(80);
WebSocketsServer webSocket(81);
MotorController motorController;

// --------------------------------------------------
// FAILSAFE
// --------------------------------------------------

unsigned long lastCommandTime = 0;
constexpr unsigned long COMMAND_TIMEOUT = 500;

bool hasReceivedCommand = false;
bool timeoutActive = false;

// --------------------------------------------------
// LAST CONTROL STATE (SERIAL LOGGING)
// --------------------------------------------------

ControlState lastControl;
bool hasPreviousControl = false;

// --------------------------------------------------
// WEBSOCKET EVENTS
// --------------------------------------------------

void webSocketEvent(
    byte clientNumber,
    WStype_t type,
    uint8_t *payload,
    size_t length)
{
    switch (type)
    {
    case WStype_DISCONNECTED:
        Serial.printf("Client %u disconnected\n", clientNumber);
        motorController.stop();
        hasReceivedCommand = false;
        timeoutActive = true;
        hasPreviousControl = false;
        break;

    case WStype_CONNECTED:
        Serial.printf("Client %u connected\n", clientNumber);
        motorController.stop();
        hasReceivedCommand = false;
        timeoutActive = false;
        break;

    case WStype_TEXT:
    {
        JsonDocument doc;

        const DeserializationError error = deserializeJson(
            doc,
            payload,
            length);

        if (error)
        {
            Serial.print("JSON parsing error: ");
            Serial.println(error.c_str());
            break;
        }

        const char *messageType = doc["type"] | "";

        if (strcmp(messageType, "control") != 0)
        {
            Serial.println("Unknown message type.");
            break;
        }

        if (
            !doc["steering"].is<int>() ||
            !doc["throttle"].is<int>() ||
            !doc["reverse"].is<int>() ||
            !doc["traction"].is<const char *>() ||
            !doc["lights"].is<bool>())
        {
            Serial.println("Missing or invalid control fields.");
            break;
        }

        const int steering = doc["steering"].as<int>();
        const int throttle = doc["throttle"].as<int>();
        const int reverse = doc["reverse"].as<int>();
        const char *traction = doc["traction"].as<const char *>();
        const bool lights = doc["lights"].as<bool>();

        if (
            steering < -100 || steering > 100 ||
            throttle < 0 || throttle > 100 ||
            reverse < 0 || reverse > 100)
        {
            Serial.println("Control values out of range.");
            break;
        }

        if (
            strcmp(traction, "4x4") != 0 &&
            strcmp(traction, "fwd") != 0 &&
            strcmp(traction, "rwd") != 0)
        {
            Serial.println("Invalid traction mode.");
            break;
        }

        ControlState currentControl;
        currentControl.steering = steering;
        currentControl.throttle = throttle;
        currentControl.reverse = reverse;
        currentControl.lights = lights;
        strncpy(
            currentControl.traction,
            traction,
            sizeof(currentControl.traction) - 1);
        currentControl.traction[sizeof(currentControl.traction) - 1] = '\0';

        // Apply every valid command to the motor controller.
        motorController.update(currentControl);

        lastCommandTime = millis();
        hasReceivedCommand = true;
        timeoutActive = false;

        const bool controlChanged =
            !hasPreviousControl ||
            steering != lastControl.steering ||
            throttle != lastControl.throttle ||
            reverse != lastControl.reverse ||
            strcmp(traction, lastControl.traction) != 0 ||
            lights != lastControl.lights;

        if (controlChanged)
        {
            Serial.println("\n========== MOTRIX CONTROL ==========");
            Serial.printf("Steering: %d\n", steering);
            Serial.printf("Throttle: %d\n", throttle);
            Serial.printf("Reverse: %d\n", reverse);
            Serial.printf("Traction: %s\n", traction);
            Serial.printf("Lights: %s\n", lights ? "ON" : "OFF");
            Serial.println("====================================\n");

            lastControl = currentControl;
            hasPreviousControl = true;
        }

        break;
    }

    default:
        break;
    }
}

// --------------------------------------------------
// SETUP
// --------------------------------------------------

void setup()
{
    Serial.begin(9600);

    if (!motorController.begin())
    {
        Serial.println("Fatal error: motor controller initialization failed.");
        while (true)
        {
            delay(1000);
        }
    }

    if (!LittleFS.begin(true))
    {
        Serial.println("LittleFS initialization failed.");
        motorController.stop();
        return;
    }

    Serial.println("LittleFS initialized.");

    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(
        IPAddress(192, 168, 4, 1),
        IPAddress(192, 168, 4, 1),
        IPAddress(255, 255, 255, 0));

    if (!WiFi.softAP(ssid, password))
    {
        Serial.println("Failed to start access point.");
        motorController.stop();
        return;
    }

    Serial.println("Access point started.");
    Serial.print("Network: ");
    Serial.println(ssid);
    Serial.print("Motrix IP: ");
    Serial.println(WiFi.softAPIP());

    server.on("/", HTTP_GET, []()
    {
        File file = LittleFS.open("/index.html", "r");

        if (!file)
        {
            server.send(404, "text/plain", "index.html not found");
            return;
        }

        server.streamFile(file, "text/html");
        file.close();
    });

    server.serveStatic("/", LittleFS, "/");
    server.begin();
    Serial.println("HTTP server started.");

    webSocket.begin();
    webSocket.onEvent(webSocketEvent);
    Serial.println("WebSocket server started.");
}

// --------------------------------------------------
// LOOP
// --------------------------------------------------

void loop()
{
    server.handleClient();
    webSocket.loop();

    if (
        hasReceivedCommand &&
        millis() - lastCommandTime > COMMAND_TIMEOUT &&
        !timeoutActive)
    {
        timeoutActive = true;
        motorController.stop();
        Serial.println("Connection timeout: motors stopped.");
    }
}
