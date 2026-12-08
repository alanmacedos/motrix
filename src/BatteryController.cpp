#include "BatteryController.h"

void BatteryController::begin()
{
    pinMode(BATTERY_PIN, INPUT);
    analogReadResolution(12);
    // 8.4 V / 11 = 0.764 V, within the ESP32 ADC 0 dB range.
    analogSetPinAttenuation(BATTERY_PIN, ADC_0db);
    lastSampleTime = millis() - SAMPLE_SPACING_MS;
    lastBatchTime = millis();
}

void BatteryController::update()
{
    const uint32_t now = millis();
    if (!sampling)
    {
        if (now - lastBatchTime < UPDATE_INTERVAL_MS) return;
        sampling = true;
        samples = 0;
        sumMillivolts = 0;
    }

    if (now - lastSampleTime < SAMPLE_SPACING_MS) return;
    lastSampleTime = now;
    sumMillivolts += analogReadMilliVolts(BATTERY_PIN);
    if (++samples < SAMPLE_COUNT) return;

    voltage = (sumMillivolts / static_cast<float>(SAMPLE_COUNT)) / 1000.0f * DIVIDER_FACTOR;
    percent = constrain(static_cast<int>((voltage - MIN_VOLTAGE) * 100.0f /
                                        (MAX_VOLTAGE - MIN_VOLTAGE)), 0, 100);
    // A near-zero ADC signal cannot be a working 2S pack. Do not show a fake charge.
    available = voltage >= 1.0f;
    lastBatchTime = now;
    sampling = false;
}
