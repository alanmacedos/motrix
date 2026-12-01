#include <Arduino.h>
#include "ServoController.h"

namespace
{
    constexpr uint8_t SERVO_PIN = 23;
    constexpr uint8_t SERVO_CHANNEL = 8;

    constexpr uint32_t SERVO_FREQUENCY = 50;
    constexpr uint8_t SERVO_RESOLUTION = 16;

    constexpr int SERVO_CENTER_DEGREES = 90;
    constexpr int SERVO_MIN_DEGREES = 45;
    constexpr int SERVO_MAX_DEGREES = 135;

    constexpr uint16_t SERVO_MIN_PULSE_US = 1000;
    constexpr uint16_t SERVO_MAX_PULSE_US = 2000;
    constexpr uint32_t SERVO_PERIOD_US = 20000;
}

bool ServoController::begin()
{
    if (initialized)
        return true;

    if (ledcSetup(SERVO_CHANNEL, SERVO_FREQUENCY, SERVO_RESOLUTION) == 0)
    {
        Serial.println("Failed to configure servo PWM.");
        return false;
    }

    ledcAttachPin(SERVO_PIN, SERVO_CHANNEL);

    initialized = true;
    center();

    return true;
}

void ServoController::setSteering(int percent)
{
    if (!initialized)
        return;

    percent = constrain(percent, -100, 100);

    const int angle = map(
        percent,
        -100,
        100,
        SERVO_MIN_DEGREES,
        SERVO_MAX_DEGREES);

    writeAngle(angle);
}

void ServoController::center()
{
    if (initialized)
        writeAngle(SERVO_CENTER_DEGREES);
}

void ServoController::writeAngle(int angle)
{
    angle = constrain(angle, SERVO_MIN_DEGREES, SERVO_MAX_DEGREES);

    const uint32_t pulse = map(
        angle,
        0,
        180,
        SERVO_MIN_PULSE_US,
        SERVO_MAX_PULSE_US);

    const uint32_t maxDuty = (1UL << SERVO_RESOLUTION) - 1UL;
    const uint32_t duty = (pulse * maxDuty) / SERVO_PERIOD_US;

    ledcWrite(SERVO_CHANNEL, duty);

    lastAngle = angle;
}

void ServoController::detach()
{
    if (initialized)
    {
        ledcWrite(SERVO_CHANNEL, 0);
        ledcDetachPin(SERVO_PIN);

        initialized = false;
    }
}
