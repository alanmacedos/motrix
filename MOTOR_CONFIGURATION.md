# Motrix motor controller configuration

## Hardware mapping

The firmware expects two DRV8833 boards, with one board assigned to each axle.

| Driver | Motor | DRV8833 inputs | ESP32 GPIO |
|---|---|---|---|
| Front | Left | IN1 / IN2 | 26 / 27 |
| Front | Right | IN3 / IN4 | 14 / 25 |
| Rear | Left | IN1 / IN2 | 16 / 17 |
| Rear | Right | IN3 / IN4 | 18 / 19 |
| Front | SLEEP | SLEEP | 33 |
| Rear | SLEEP | SLEEP | 32 |

Connect each driver's logic ground to ESP32 ground. The motor supply and logic supply must follow the DRV8833 board's electrical requirements. Do not power the motors from an ESP32 GPIO.

## Traction modes

- `4x4`: front and rear drivers enabled; all four motors receive the same left/right side commands.
- `fwd`: only the front driver is enabled; the rear driver is put to sleep.
- `rwd`: only the rear driver is enabled; the front driver is put to sleep.

Steering uses differential mixing: left speed = drive + steering, right speed = drive - steering. The result is normalized to the -100..100 range. Positive steering means right; negative steering means left. Steering with zero throttle can pivot the vehicle in place.

Forward and reverse sliders are combined as `throttle - reverse`. If both are nonzero, the larger value determines the resulting direction.

## PWM and safety

Each of the eight motor inputs is attached independently using the Arduino-ESP32 3.x `ledcAttach()` API at 20 kHz and 8-bit resolution. The PWM duty is written using the GPIO number with `ledcWrite()`.

Both SLEEP pins are held LOW during initialization. Drivers are enabled only when the selected traction mode requires movement. A WebSocket disconnect or a 500 ms command timeout stops all four motors and puts both drivers to sleep.

## Motor direction calibration

The four `*_INVERTED` constants in `src/MotorController.cpp` default to `false`. With the vehicle raised so the wheels cannot touch the ground, test at low speed. If an individual wheel turns opposite to the intended forward direction, change only that motor's corresponding constant to `true` and upload again.

## Build status

The source was reviewed against the Arduino-ESP32 3.x LEDC API, but a PlatformIO build was not run in this environment. Compile with the project's configured PlatformIO environment before connecting the motors.
