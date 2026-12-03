#ifndef MOTRIX_PWM_COMPAT_H
#define MOTRIX_PWM_COMPAT_H

#include <Arduino.h>

// Arduino-ESP32 3.x addresses LEDC by GPIO. Arduino-ESP32 2.x
// addresses LEDC by channel, so this project assigns a stable channel
// to every PWM output used by the Motrix firmware.
namespace MotrixPwm
{
    inline int channelForPin(uint8_t pin)
    {
        switch (pin)
        {
        case 26: return 0;
        case 27: return 1;
        case 14: return 2;
        case 25: return 3;
        case 16: return 4;
        case 17: return 5;
        case 18: return 6;
        case 19: return 7;
        case 23: return 8;
        default: return -1;
        }
    }

    inline bool attach(uint8_t pin, uint32_t frequency, uint8_t resolution)
    {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
        return ledcAttach(pin, frequency, resolution);
#else
        const int channel = channelForPin(pin);
        if (channel < 0)
            return false;

        const double configuredFrequency = ledcSetup(channel, frequency, resolution);
        if (configuredFrequency <= 0)
            return false;

        ledcAttachPin(pin, channel);
        return true;
#endif
    }

    inline bool write(uint8_t pin, uint32_t duty)
    {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
        return ledcWrite(pin, duty);
#else
        const int channel = channelForPin(pin);
        if (channel < 0)
            return false;

        ledcWrite(channel, duty);
        return true;
#endif
    }

    inline void detach(uint8_t pin)
    {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
        ledcDetach(pin);
#else
        ledcDetachPin(pin);
#endif
    }
}

#endif
