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
    bool frontDriverEnabled = false;
    bool rearDriverEnabled = false;

    void setDriverEnabled(uint8_t sleepPin, bool enabled, bool &currentState);
    void writeMotor(uint8_t pinA, uint8_t pinB, int speed, bool inverted);
};

#endif