#include <Arduino.h>
#include <cstdlib>
#include <cstring>

#include "MotorController.h"
#include "PwmCompat.h"

namespace
{
    // One DRV8833:
    //   Bridge A (AIN1/AIN2) -> both front motors in parallel.
    //   Bridge B (BIN1/BIN2) -> both rear motors in parallel.
    constexpr uint8_t FRONT_IN1_PIN = 26;
    constexpr uint8_t FRONT_IN2_PIN = 27;
    constexpr uint8_t REAR_IN1_PIN = 16;
    constexpr uint8_t REAR_IN2_PIN = 17;
    constexpr uint8_t DRIVER_SLEEP_PIN = 33;

    constexpr uint32_t PWM_FREQUENCY = 20000;
    constexpr uint8_t PWM_RESOLUTION = 8;
    constexpr uint32_t PWM_MAX_DUTY = (1U << PWM_RESOLUTION) - 1U;

    // Set true only if both motors on the corresponding axle require
    // their polarity reversed together. Individual correction must be
    // made by swapping the leads of that motor before paralleling them.
    constexpr bool FRONT_AXLE_INVERTED = false;
    constexpr bool REAR_AXLE_INVERTED = false;

    constexpr uint32_t DRIVER_WAKEUP_TIME_US = 1000;

    constexpr uint8_t MOTOR_PWM_PINS[] = {
        FRONT_IN1_PIN, FRONT_IN2_PIN,
        REAR_IN1_PIN, REAR_IN2_PIN};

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
    pinMode(DRIVER_SLEEP_PIN, OUTPUT);
    digitalWrite(DRIVER_SLEEP_PIN, LOW);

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

            digitalWrite(DRIVER_SLEEP_PIN, LOW);
            return false;
        }

        MotrixPwm::write(pin, 0);
    }

    initialized = true;
    driverEnabled = false;

    Serial.println("[MOTOR] Initialized: 1x DRV8833, Bridge A=front axle, Bridge B=rear axle.");
    Serial.printf("[MOTOR] GPIO front IN1/IN2=%u/%u, rear IN1/IN2=%u/%u, nSLEEP=%u\n",
                  FRONT_IN1_PIN, FRONT_IN2_PIN,
                  REAR_IN1_PIN, REAR_IN2_PIN, DRIVER_SLEEP_PIN);
    Serial.println("[MOTOR] Two motors per axle are expected in parallel; each axle shares one bridge command.");

    return true;
}

void MotorController::update(const ControlState &control)
{
    if (!initialized)
        return;

    // The two motors on each axle are electrically paralleled and therefore
    // receive the same speed and direction. Steering is mechanical (servo).
    const int drive = clampPercent(control.throttle - control.reverse);

    const bool useFront =
        strcmp(control.traction, "4x4") == 0 ||
        strcmp(control.traction, "fwd") == 0;

    const bool useRear =
        strcmp(control.traction, "4x4") == 0 ||
        strcmp(control.traction, "rwd") == 0;

    const int frontSpeed = (useFront && drive != 0) ? drive : 0;
    const int rearSpeed = (useRear && drive != 0) ? drive : 0;
    const bool needsPower = (frontSpeed != 0 || rearSpeed != 0);

    // Establish a safe coast state before waking or changing the bridges.
    if (!needsPower)
    {
        writeAxle(FRONT_IN1_PIN, FRONT_IN2_PIN, 0, FRONT_AXLE_INVERTED);
        writeAxle(REAR_IN1_PIN, REAR_IN2_PIN, 0, REAR_AXLE_INVERTED);
        setDriverEnabled(false);
        return;
    }

    setDriverEnabled(true);

    writeAxle(FRONT_IN1_PIN, FRONT_IN2_PIN, frontSpeed, FRONT_AXLE_INVERTED);
    writeAxle(REAR_IN1_PIN, REAR_IN2_PIN, rearSpeed, REAR_AXLE_INVERTED);
}

void MotorController::stop()
{
    if (!initialized)
        return;

    writeAxle(FRONT_IN1_PIN, FRONT_IN2_PIN, 0, FRONT_AXLE_INVERTED);
    writeAxle(REAR_IN1_PIN, REAR_IN2_PIN, 0, REAR_AXLE_INVERTED);
    setDriverEnabled(false);
}

void MotorController::setDriverEnabled(bool enabled)
{
    if (enabled == driverEnabled)
        return;

    digitalWrite(DRIVER_SLEEP_PIN, enabled ? HIGH : LOW);
    driverEnabled = enabled;

    if (enabled)
        delayMicroseconds(DRIVER_WAKEUP_TIME_US);
}

void MotorController::writeAxle(
    uint8_t input1Pin,
    uint8_t input2Pin,
    int speed,
    bool inverted)
{
    speed = clampPercent(speed);

    if (inverted)
        speed = -speed;

    const uint32_t duty =
        (static_cast<uint32_t>(abs(speed)) * PWM_MAX_DUTY) / 100U;

    if (speed > 0)
    {
        MotrixPwm::write(input1Pin, duty);
        MotrixPwm::write(input2Pin, 0);
    }
    else if (speed < 0)
    {
        MotrixPwm::write(input1Pin, 0);
        MotrixPwm::write(input2Pin, duty);
    }
    else
    {
        // DRV8833 0/0 = coast / fast decay.
        MotrixPwm::write(input1Pin, 0);
        MotrixPwm::write(input2Pin, 0);
    }
}
