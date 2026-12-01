#ifndef SERVO_CONTROLLER_H
#define SERVO_CONTROLLER_H

#include <Arduino.h>

class ServoController
{
public:
    bool begin();
    void setSteering(int percent);
    void center();
    void detach();

private:
    bool initialized = false;
    int lastAngle = 90;
    void writeAngle(int angle);
};

#endif
