#include <Arduino.h>
#include <cstdlib>
#include <cmath>

#include "MotorController.h"
#include "PwmCompat.h"

namespace
{
    // One DRV8833:
    //   Bridge A (AIN1/AIN2) -> both left motors in parallel.
    //   Bridge B (BIN1/BIN2) -> both right motors in parallel.
    constexpr uint8_t LEFT_IN1_PIN = 26;
    constexpr uint8_t LEFT_IN2_PIN = 27;
    constexpr uint8_t RIGHT_IN1_PIN = 16;
    constexpr uint8_t RIGHT_IN2_PIN = 17;
    constexpr uint8_t DRIVER_SLEEP_PIN = 33;

    constexpr uint32_t PWM_FREQUENCY = 20000;
    constexpr uint8_t PWM_RESOLUTION = 8;
    constexpr uint32_t PWM_MAX_DUTY = (1U << PWM_RESOLUTION) - 1U;

    // Set true only if both motors on the corresponding side require
    // their polarity reversed together. Individual correction must be
    // made by swapping the leads of that motor before paralleling them.
    constexpr bool LEFT_SIDE_INVERTED = false;
    constexpr bool RIGHT_SIDE_INVERTED = false;

    // Steering assist: 0.50 = inner side runs at 50% less PWM duty.
    constexpr float TURN_SPEED_REDUCTION = 0.50f;
    static_assert(TURN_SPEED_REDUCTION >= 0.0f && TURN_SPEED_REDUCTION <= 1.0f,
                  "Turn speed reduction must be between 0 and 1");

    constexpr uint32_t DRIVER_WAKEUP_TIME_US = 1000;

    constexpr uint8_t MOTOR_PWM_PINS[] = {
        LEFT_IN1_PIN, LEFT_IN2_PIN,
        RIGHT_IN1_PIN, RIGHT_IN2_PIN};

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

    Serial.println("[MOTOR] Initialized: 1x DRV8833, Bridge A=left side, Bridge B=right side.");
    Serial.printf("[MOTOR] GPIO left IN1/IN2=%u/%u, right IN1/IN2=%u/%u, nSLEEP=%u\n",
                  LEFT_IN1_PIN, LEFT_IN2_PIN,
                  RIGHT_IN1_PIN, RIGHT_IN2_PIN, DRIVER_SLEEP_PIN);
    Serial.println("[MOTOR] Two motors per side are expected in parallel; each side shares one bridge command.");

    return true;
}

void MotorController::update(const ControlState &control)
{
    if (!initialized)
        return;

    // Both sides are always driven (4x4); steering also commands the servo.
    const int drive = clampPercent(control.throttle - control.reverse);
    const int reducedDrive = static_cast<int>(roundf(drive * (1.0f - TURN_SPEED_REDUCTION)));
    const int leftSpeed = control.steering < 0 ? reducedDrive : drive;
    const int rightSpeed = control.steering > 0 ? reducedDrive : drive;
    const bool needsPower = drive != 0;

    // Establish a safe coast state before waking or changing the bridges.
    if (!needsPower)
    {
        writeSide(LEFT_IN1_PIN, LEFT_IN2_PIN, 0, LEFT_SIDE_INVERTED);
        writeSide(RIGHT_IN1_PIN, RIGHT_IN2_PIN, 0, RIGHT_SIDE_INVERTED);
        setDriverEnabled(false);
        return;
    }

    setDriverEnabled(true);

    writeSide(LEFT_IN1_PIN, LEFT_IN2_PIN, leftSpeed, LEFT_SIDE_INVERTED);
    writeSide(RIGHT_IN1_PIN, RIGHT_IN2_PIN, rightSpeed, RIGHT_SIDE_INVERTED);
}

void MotorController::stop()
{
    if (!initialized)
        return;

    writeSide(LEFT_IN1_PIN, LEFT_IN2_PIN, 0, LEFT_SIDE_INVERTED);
    writeSide(RIGHT_IN1_PIN, RIGHT_IN2_PIN, 0, RIGHT_SIDE_INVERTED);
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

void MotorController::writeSide(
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
