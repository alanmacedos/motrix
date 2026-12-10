#ifndef MOTOR_PINS_H
#define MOTOR_PINS_H

#include <stdint.h>

namespace MotorPins
{
#if defined(MOTRIX_DRV8833_BENCH_PINS)
    // Reuse the front driver's input order from e54f5b7 with one DRV8833.
    constexpr uint8_t LEFT_IN1 = 26;
    constexpr uint8_t LEFT_IN2 = 27;
    constexpr uint8_t RIGHT_IN1 = 14;
    constexpr uint8_t RIGHT_IN2 = 25;
#else
    constexpr uint8_t LEFT_IN1 = 25;
    constexpr uint8_t LEFT_IN2 = 26;
    constexpr uint8_t RIGHT_IN1 = 27;
    constexpr uint8_t RIGHT_IN2 = 14;
#endif
    constexpr uint8_t DRIVER_SLEEP = 33;
}

#endif
