#ifndef MOTOR_PINS_H
#define MOTOR_PINS_H

#include <stdint.h>

namespace MotorPins
{
    // Front DRV8833 pinout from development at 06d356b.
    constexpr uint8_t LEFT_IN1 = 26;
    constexpr uint8_t LEFT_IN2 = 27;
    constexpr uint8_t RIGHT_IN1 = 14;
    constexpr uint8_t RIGHT_IN2 = 25;
    constexpr uint8_t DRIVER_SLEEP = 33;
}

#endif
