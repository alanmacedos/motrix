#include <Arduino.h>
#include <cstdlib>

#include "MotorController.h"
#include "MotorPins.h"
#include "PwmCompat.h"

namespace
{
    constexpr uint32_t PWM_FREQUENCY = 20000;
    constexpr uint8_t PWM_RESOLUTION = 8;
    constexpr uint32_t PWM_MAX_DUTY = (1U << PWM_RESOLUTION) - 1U;

    // Set true only if both motors on the corresponding side require
    // their polarity reversed together. Individual correction must be
    // made by swapping the leads of that motor before paralleling them.
    constexpr bool LEFT_SIDE_INVERTED = false;
    constexpr bool RIGHT_SIDE_INVERTED = false;

    constexpr int MAX_TURN_REDUCTION_PERCENT = 50;

    constexpr uint32_t DRIVER_WAKEUP_TIME_US = 1000;

    constexpr uint8_t MOTOR_PWM_PINS[] = {
        MotorPins::LEFT_IN1, MotorPins::LEFT_IN2,
        MotorPins::RIGHT_IN1, MotorPins::RIGHT_IN2};

    int clampPercent(int value)
    {
        return constrain(value, -100, 100);
    }
}

bool MotorController::begin()
{
    if (initialized)
        return true;

    // Keep the single driver asleep while configuring its four logic inputs.
    pinMode(MotorPins::DRIVER_SLEEP, OUTPUT);
    digitalWrite(MotorPins::DRIVER_SLEEP, LOW);

    for (const uint8_t pin : MOTOR_PWM_PINS)
    {
        if (!MotrixPwm::attach(pin, PWM_FREQUENCY, PWM_RESOLUTION))
        {
            Serial.printf("[MOTOR][ERROR] Failed to attach PWM to GPIO %u\n", pin);

            for (const uint8_t cleanupPin : MOTOR_PWM_PINS)
            {
                MotrixPwm::detach(cleanupPin);
                pinMode(cleanupPin, OUTPUT);
                digitalWrite(cleanupPin, LOW);
            }

            digitalWrite(MotorPins::DRIVER_SLEEP, LOW);
            return false;
        }

        MotrixPwm::write(pin, 0);
    }

    initialized = true;
    driverEnabled = false;

    Serial.println("[MOTOR] Initialized: 1x DRV8833, Bridge A=left side, Bridge B=right side.");
    Serial.printf("[MOTOR] GPIO left IN1/IN2=%u/%u, right IN1/IN2=%u/%u, nSLEEP=%u\n",
                  MotorPins::LEFT_IN1, MotorPins::LEFT_IN2,
                  MotorPins::RIGHT_IN1, MotorPins::RIGHT_IN2, MotorPins::DRIVER_SLEEP);
    Serial.printf("[MOTOR] PWM %lu Hz, %u-bit, nSLEEP wake-up %lu us\n",
                  static_cast<unsigned long>(PWM_FREQUENCY), PWM_RESOLUTION,
                  static_cast<unsigned long>(DRIVER_WAKEUP_TIME_US));
    Serial.println("[MOTOR] Two motors per side are expected in parallel; each side shares one bridge command.");

    return true;
}

void MotorController::update(const ControlState &control)
{
    if (!initialized)
        return;

    const int drive = clampPercent(control.throttle - control.reverse);
    if (drive == 0)
    {
        stop();
        return;
    }

    const int steering = clampPercent(control.steering);
    const int duty = drive * static_cast<int>(PWM_MAX_DUTY) / 100;
    // Truncating the reduction keeps it within the limit at 8-bit resolution.
    const int innerDuty = duty - duty * abs(steering) * MAX_TURN_REDUCTION_PERCENT / 10000;

    setDriverEnabled(true);
    writeSide(MotorPins::LEFT_IN1, MotorPins::LEFT_IN2,
              steering < 0 ? innerDuty : duty, LEFT_SIDE_INVERTED);
    writeSide(MotorPins::RIGHT_IN1, MotorPins::RIGHT_IN2,
              steering > 0 ? innerDuty : duty, RIGHT_SIDE_INVERTED);
}

void MotorController::stop()
{
    if (!initialized)
        return;

    writeSide(MotorPins::LEFT_IN1, MotorPins::LEFT_IN2, 0, LEFT_SIDE_INVERTED);
    writeSide(MotorPins::RIGHT_IN1, MotorPins::RIGHT_IN2, 0, RIGHT_SIDE_INVERTED);
    setDriverEnabled(false);
}

void MotorController::setDriverEnabled(bool enabled)
{
    if (enabled == driverEnabled)
        return;

    digitalWrite(MotorPins::DRIVER_SLEEP, enabled ? HIGH : LOW);
    driverEnabled = enabled;

    if (enabled)
        delayMicroseconds(DRIVER_WAKEUP_TIME_US);
}

void MotorController::writeSide(
    uint8_t input1Pin,
    uint8_t input2Pin,
    int signedDuty,
    bool inverted)
{
    if (inverted)
        signedDuty = -signedDuty;

    if (signedDuty > 0)
    {
        MotrixPwm::write(input2Pin, 0);
        MotrixPwm::write(input1Pin, signedDuty);
    }
    else if (signedDuty < 0)
    {
        MotrixPwm::write(input1Pin, 0);
        MotrixPwm::write(input2Pin, -signedDuty);
    }
    else
    {
        // DRV8833 0/0 = coast / fast decay.
        MotrixPwm::write(input1Pin, 0);
        MotrixPwm::write(input2Pin, 0);
    }
}
