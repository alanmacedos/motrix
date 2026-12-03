#include <Arduino.h>
#include "ServoController.h"
#include "PwmCompat.h"

namespace
{
    constexpr uint8_t SERVO_PIN = 23;
    constexpr uint32_t SERVO_FREQUENCY = 50;
    constexpr uint8_t SERVO_RESOLUTION = 16;

    constexpr int SERVO_CENTER_DEGREES = 90;
    constexpr int SERVO_MIN_DEGREES = 45;
    constexpr int SERVO_MAX_DEGREES = 135;

    // MG90S datasheet: 1.0 ms = left, 1.5 ms = center, 2.0 ms = right.
    constexpr uint16_t SERVO_MIN_PULSE_US = 1000;
    constexpr uint16_t SERVO_MAX_PULSE_US = 2000;
    constexpr uint32_t SERVO_PERIOD_US = 20000;
    constexpr uint32_t SERVO_MAX_DUTY = (1UL << SERVO_RESOLUTION) - 1UL;
}

bool ServoController::begin()
{
    if (initialized)
        return true;

    Serial.println("[SERVO] Initializing MG90S...");
    Serial.printf("[SERVO] GPIO=%u, frequency=%lu Hz, resolution=%u-bit\n",
                  static_cast<unsigned int>(SERVO_PIN),
                  static_cast<unsigned long>(SERVO_FREQUENCY), SERVO_RESOLUTION);

    // Arduino-ESP32 3.x LEDC API: attach PWM directly to the GPIO.
    if (!MotrixPwm::attach(SERVO_PIN, SERVO_FREQUENCY, SERVO_RESOLUTION))
    {
        Serial.printf("[SERVO][ERROR] ledcAttach failed on GPIO %u\n", SERVO_PIN);
        return false;
    }

    initialized = true;
    writeAngle(SERVO_CENTER_DEGREES);

    Serial.printf("[SERVO] Ready. GPIO=%u, center=%d deg, pulse=%u us, duty=%lu/%lu\n",
                  static_cast<unsigned int>(SERVO_PIN), lastAngle,
                  static_cast<unsigned int>(lastPulseUs),
                  static_cast<unsigned long>((static_cast<uint32_t>(lastPulseUs) * SERVO_MAX_DUTY) / SERVO_PERIOD_US),
                  static_cast<unsigned long>(SERVO_MAX_DUTY));
    return true;
}

void ServoController::setSteering(int percent)
{
    if (!initialized)
    {
        Serial.println("[SERVO][ERROR] Steering command ignored: controller not initialized");
        return;
    }

    percent = constrain(percent, -100, 100);
    const int angle = map(percent, -100, 100, SERVO_MIN_DEGREES, SERVO_MAX_DEGREES);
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

    // The mechanical steering range is limited to 45..135 degrees.
    // This produces approximately 1.25..1.75 ms pulses, centered at 1.5 ms.
    const uint16_t pulse = static_cast<uint16_t>(
        map(angle, 0, 180, SERVO_MIN_PULSE_US, SERVO_MAX_PULSE_US));

    const uint32_t duty =
        (static_cast<uint32_t>(pulse) * SERVO_MAX_DUTY) / SERVO_PERIOD_US;

    if (!MotrixPwm::write(SERVO_PIN, duty))
    {
        Serial.printf("[SERVO][ERROR] ledcWrite failed. GPIO=%u angle=%d pulse=%u us duty=%lu\n",
                      static_cast<unsigned int>(SERVO_PIN), angle,
                      static_cast<unsigned int>(pulse), static_cast<unsigned long>(duty));
        return;
    }

    lastAngle = angle;
    lastPulseUs = pulse;
}

void ServoController::detach()
{
    if (!initialized)
        return;

    MotrixPwm::write(SERVO_PIN, 0);
    MotrixPwm::detach(SERVO_PIN);
    initialized = false;
    Serial.printf("[SERVO] PWM detached from GPIO %u\n", SERVO_PIN);
}

int ServoController::getLastAngle() const { return lastAngle; }
uint16_t ServoController::getLastPulseUs() const { return lastPulseUs; }
bool ServoController::isInitialized() const { return initialized; }
