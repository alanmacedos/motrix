#include <Arduino.h>
#include "LightingController.h"

bool LightingController::begin()
{
    pinMode(LIGHTS_PIN, OUTPUT);
    digitalWrite(LIGHTS_PIN, LOW);

    analogReadResolution(12);
    analogSetPinAttenuation(LDR_PIN, ADC_11db);

    rawReading = analogRead(LDR_PIN);
    // Initial state is conservative: dark is assumed until a bright reading is confirmed.
    dark = rawReading < DARK_THRESHOLD;
    lightsOn = dark;
    digitalWrite(LIGHTS_PIN, lightsOn ? HIGH : LOW);
    initialized = true;
    lastSampleTime = millis();

    Serial.printf("Lighting controller initialized. LDR=%d\n", rawReading);
    return true;
}

void LightingController::update(bool manualRequest)
{
    if (!initialized) return;

    if (millis() - lastSampleTime >= SAMPLE_INTERVAL_MS)
    {
        lastSampleTime = millis();
        uint32_t total = 0;
        for (uint8_t i = 0; i < SAMPLE_COUNT; ++i)
        {
            total += analogRead(LDR_PIN);
            delayMicroseconds(150);
        }
        rawReading = total / SAMPLE_COUNT;

        if (!dark && rawReading < DARK_THRESHOLD)
            dark = true;
        else if (dark && rawReading > LIGHT_THRESHOLD)
            dark = false;
    }

    // Darkness always overrides the user's manual OFF request.
    lightsOn = dark || manualRequest;
    digitalWrite(LIGHTS_PIN, lightsOn ? HIGH : LOW);
}

bool LightingController::isOn() const { return lightsOn; }
bool LightingController::isDark() const { return dark; }
int LightingController::getRawReading() const { return rawReading; }
