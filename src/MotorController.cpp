#include <Arduino.h>
#include <cstdlib>
#include <cstring>
#include "MotorController.h"

namespace
{
    // Front DRV8833: left and right front motors.
    constexpr uint8_t FRONT_LEFT_IN1_PIN = 26;
    constexpr uint8_t FRONT_LEFT_IN2_PIN = 27;
    constexpr uint8_t FRONT_RIGHT_IN1_PIN = 14;
    constexpr uint8_t FRONT_RIGHT_IN2_PIN = 25;
    constexpr uint8_t FRONT_SLEEP_PIN = 33;

    // Rear DRV8833: left and right rear motors.
    constexpr uint8_t REAR_LEFT_IN1_PIN = 16;
    constexpr uint8_t REAR_LEFT_IN2_PIN = 17;
    constexpr uint8_t REAR_RIGHT_IN1_PIN = 18;
    constexpr uint8_t REAR_RIGHT_IN2_PIN = 19;
    constexpr uint8_t REAR_SLEEP_PIN = 32;

    constexpr uint32_t PWM_FREQUENCY = 20000;
    constexpr uint8_t PWM_RESOLUTION = 8;
    constexpr uint32_t PWM_MAX_DUTY = (1U << PWM_RESOLUTION) - 1U;

    // Change an individual value to true if that motor runs in the
    // opposite direction during the first low-speed movement test.
    constexpr bool FRONT_LEFT_INVERTED = false;
    constexpr bool FRONT_RIGHT_INVERTED = false;
    constexpr bool REAR_LEFT_INVERTED = false;
    constexpr bool REAR_RIGHT_INVERTED = false;

    constexpr uint32_t DRIVER_WAKEUP_TIME_US = 1000;

    constexpr uint8_t MOTOR_INPUT_PINS[] = {
        FRONT_LEFT_IN1_PIN,
        FRONT_LEFT_IN2_PIN,
        FRONT_RIGHT_IN1_PIN,
        FRONT_RIGHT_IN2_PIN,
        REAR_LEFT_IN1_PIN,
        REAR_LEFT_IN2_PIN,
        REAR_RIGHT_IN1_PIN,
        REAR_RIGHT_IN2_PIN};

    int clampPercent(int value)
    {
        return constrain(value, -100, 100);
    }

    void mixDifferentialDrive(int drive, int steering, int &left, int &right)
    {
        left = drive + steering;
        right = drive - steering;

        const int leftMagnitude = abs(left);
        const int rightMagnitude = abs(right);
        const int maximum = leftMagnitude > rightMagnitude ? leftMagnitude : rightMagnitude;

        if (maximum > 100)
        {
            left = (left * 100) / maximum;
            right = (right * 100) / maximum;
        }

        left = clampPercent(left);
        right = clampPercent(right);
    }
}

bool MotorController::begin()
{
    if (initialized)
    {
        return true;
    }

    // Keep both drivers disabled while configuring their PWM inputs.
    pinMode(FRONT_SLEEP_PIN, OUTPUT);
    pinMode(REAR_SLEEP_PIN, OUTPUT);
    digitalWrite(FRONT_SLEEP_PIN, LOW);
    digitalWrite(REAR_SLEEP_PIN, LOW);

    for (uint8_t pin : MOTOR_INPUT_PINS)
    {
        if (!ledcAttach(pin, PWM_FREQUENCY, PWM_RESOLUTION))
        {
            Serial.printf("Failed to attach PWM to GPIO %u\n", pin);

            for (uint8_t cleanupPin : MOTOR_INPUT_PINS)
            {
                ledcDetach(cleanupPin);
                pinMode(cleanupPin, OUTPUT);
                digitalWrite(cleanupPin, LOW);
            }

            return false;
        }

        ledcWrite(pin, 0);
    }

    initialized = true;
    frontDriverEnabled = false;
    rearDriverEnabled = false;

    Serial.println("Motor controller initialized (2x DRV8833, 4 motors).");
    return true;
}

void MotorController::update(const ControlState &control)
{
    if (!initialized)
    {
        return;
    }

    // Forward and reverse controls are combined into one signed command.
    // If both sliders are active, the larger value determines direction.
    const int drive = clampPercent(control.throttle - control.reverse);
    const int steering = clampPercent(control.steering);

    int leftSpeed = 0;
    int rightSpeed = 0;
    mixDifferentialDrive(drive, steering, leftSpeed, rightSpeed);

    const bool useFront =
        strcmp(control.traction, "4x4") == 0 ||
        strcmp(control.traction, "fwd") == 0;

    const bool useRear =
        strcmp(control.traction, "4x4") == 0 ||
        strcmp(control.traction, "rwd") == 0;

    const bool frontNeedsPower =
        useFront && (leftSpeed != 0 || rightSpeed != 0);

    const bool rearNeedsPower =
        useRear && (leftSpeed != 0 || rightSpeed != 0);

    setDriverEnabled(FRONT_SLEEP_PIN, frontNeedsPower, frontDriverEnabled);
    setDriverEnabled(REAR_SLEEP_PIN, rearNeedsPower, rearDriverEnabled);

    if (useFront && frontDriverEnabled)
    {
        writeMotor(
            FRONT_LEFT_IN1_PIN,
            FRONT_LEFT_IN2_PIN,
            leftSpeed,
            FRONT_LEFT_INVERTED);

        writeMotor(
            FRONT_RIGHT_IN1_PIN,
            FRONT_RIGHT_IN2_PIN,
            rightSpeed,
            FRONT_RIGHT_INVERTED);
    }
    else
    {
        writeMotor(FRONT_LEFT_IN1_PIN, FRONT_LEFT_IN2_PIN, 0, false);
        writeMotor(FRONT_RIGHT_IN1_PIN, FRONT_RIGHT_IN2_PIN, 0, false);
    }

    if (useRear && rearDriverEnabled)
    {
        writeMotor(
            REAR_LEFT_IN1_PIN,
            REAR_LEFT_IN2_PIN,
            leftSpeed,
            REAR_LEFT_INVERTED);

        writeMotor(
            REAR_RIGHT_IN1_PIN,
            REAR_RIGHT_IN2_PIN,
            rightSpeed,
            REAR_RIGHT_INVERTED);
    }
    else
    {
        writeMotor(REAR_LEFT_IN1_PIN, REAR_LEFT_IN2_PIN, 0, false);
        writeMotor(REAR_RIGHT_IN1_PIN, REAR_RIGHT_IN2_PIN, 0, false);
    }
}

void MotorController::stop()
{
    if (!initialized)
    {
        return;
    }

    // Set all H-bridge inputs low before putting the drivers to sleep.
    writeMotor(FRONT_LEFT_IN1_PIN, FRONT_LEFT_IN2_PIN, 0, false);
    writeMotor(FRONT_RIGHT_IN1_PIN, FRONT_RIGHT_IN2_PIN, 0, false);
    writeMotor(REAR_LEFT_IN1_PIN, REAR_LEFT_IN2_PIN, 0, false);
    writeMotor(REAR_RIGHT_IN1_PIN, REAR_RIGHT_IN2_PIN, 0, false);

    digitalWrite(FRONT_SLEEP_PIN, LOW);
    digitalWrite(REAR_SLEEP_PIN, LOW);

    frontDriverEnabled = false;
    rearDriverEnabled = false;
}

void MotorController::setDriverEnabled(
    uint8_t sleepPin,
    bool enabled,
    bool &currentState)
{
    if (enabled == currentState)
    {
        return;
    }

    digitalWrite(sleepPin, enabled ? HIGH : LOW);
    currentState = enabled;

    if (enabled)
    {
        delayMicroseconds(DRIVER_WAKEUP_TIME_US);
    }
}

void MotorController::writeMotor(
    uint8_t inputA,
    uint8_t inputB,
    int speed,
    bool inverted)
{
    speed = clampPercent(speed);

    if (inverted)
    {
        speed = -speed;
    }

    const uint32_t duty =
        (static_cast<uint32_t>(abs(speed)) * PWM_MAX_DUTY) / 100U;

    if (speed > 0)
    {
        ledcWrite(inputA, duty);
        ledcWrite(inputB, 0);
    }
    else if (speed < 0)
    {
        ledcWrite(inputA, 0);
        ledcWrite(inputB, duty);
    }
    else
    {
        ledcWrite(inputA, 0);
        ledcWrite(inputB, 0);
    }
}
