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

    int getLastAngle() const;
    uint16_t getLastPulseUs() const;
    bool isInitialized() const;

private:
    bool initialized = false;
    int lastAngle = 90;
    uint16_t lastPulseUs = 1500;
    void writeAngle(int angle);
};

#endif
