#ifndef BATTERY_CONTROLLER_H
#define BATTERY_CONTROLLER_H

#include <Arduino.h>

class BatteryController
{
public:
    void begin();
    void update();
    bool isAvailable() const { return available; }
    float getVoltage() const { return voltage; }
    int getPercent() const { return percent; }
    bool isLow() const { return available && percent <= LOW_BATTERY_PERCENT; }

private:
    static constexpr uint8_t BATTERY_PIN = 34;
    // 100k (battery positive to ADC) / 10k (ADC to GND).
    static constexpr float DIVIDER_FACTOR = 11.0f;
    static constexpr float MIN_VOLTAGE = 6.4f;
    static constexpr float MAX_VOLTAGE = 8.4f;
    static constexpr int LOW_BATTERY_PERCENT = 20;
    static constexpr uint8_t SAMPLE_COUNT = 10;
    static constexpr uint32_t SAMPLE_SPACING_MS = 5;
    static constexpr uint32_t UPDATE_INTERVAL_MS = 2000;

    bool available = false;
    float voltage = 0.0f;
    int percent = 0;
    uint8_t samples = 0;
    uint32_t sumMillivolts = 0;
    uint32_t lastSampleTime = 0;
    uint32_t lastBatchTime = 0;
    bool sampling = true;
};

#endif
