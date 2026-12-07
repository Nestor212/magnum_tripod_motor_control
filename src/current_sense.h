#pragma once

#include <Arduino.h>

#include "motor.h"

namespace tbl {

struct CurrentSenseReading {
    uint16_t raw;
    float volts;
    float currentA;
    bool valid;
};

void serviceCurrentSense(Motor &motor);
CurrentSenseReading readMotorCurrent(const Motor &motor);

}  // namespace tbl
