#ifndef CONTROL_STATE_H
#define CONTROL_STATE_H

struct ControlState
{
    int steering = 0; // -100: left, 100: right
    int throttle = 0; // 0 to 100
    int reverse = 0;  // 0 to 100
    char traction[4] = "rwd";
    bool lights = false;
};

#endif
