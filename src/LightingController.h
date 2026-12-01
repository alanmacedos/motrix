#ifndef LIGHTING_CONTROLLER_H
#define LIGHTING_CONTROLLER_H

#include <Arduino.h>

class LightingController
{
public:
    bool begin();
    void update(bool manualRequest);
    bool isOn() const;
    bool isDark() const;
    int getRawReading() const;

private:
    bool initialized = false;
    bool dark = false;
    bool lightsOn = false;
    int rawReading = 0;
    uint32_t lastSampleTime = 0;

    static constexpr uint8_t LDR_PIN = 34;
    static constexpr uint8_t LIGHTS_PIN = 22;
    static constexpr int DARK_THRESHOLD = 1800;
    static constexpr int LIGHT_THRESHOLD = 2050;
    static constexpr uint32_t SAMPLE_INTERVAL_MS = 100;
    static constexpr uint8_t SAMPLE_COUNT = 8;
};

#endif
