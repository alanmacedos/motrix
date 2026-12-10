#ifndef MOTOR_CONTROLLER_H
#define MOTOR_CONTROLLER_H

#include <Arduino.h>
#include "ControlState.h"

class MotorController
{
public:
    bool begin();
    void update(const ControlState &control);
    void stop();

private:
    bool initialized = false;
    bool driverEnabled = false;

    void setDriverEnabled(bool enabled);
    void writeSide(uint8_t input1Pin, uint8_t input2Pin, int speedPercent, bool inverted);
};

#endif
