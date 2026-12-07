#include "current_sense.h"

#include "config.h"

namespace tbl {


float senseVoltageToMotorCurrent(float volts) {
    constexpr float R_SENSE = 1000.0f;

    // Datasheet typical calibration points
    constexpr float I_LOW = 0.2f;
    constexpr float K_LOW = 1900.0f;

    constexpr float I_HIGH = 3.5f;
    constexpr float K_HIGH = 1540.0f;

    // Convert ADC voltage to CS output current
    const float senseCurrent = volts / R_SENSE;

    const float senseLow = I_LOW / K_LOW;
    const float senseHigh = I_HIGH / K_HIGH;

    if (senseCurrent <= 0.0f) {
        return 0.0f;
    }

    // Low-current approximation
    if (senseCurrent <= senseLow) {
        return senseCurrent * K_LOW;
    }

    // Interpolate between datasheet points
    if (senseCurrent < senseHigh) {
        const float fraction =
            (senseCurrent - senseLow) /
            (senseHigh - senseLow);

        return I_LOW +
            fraction * (I_HIGH - I_LOW);
    }

    // Higher-current approximation
    return senseCurrent * K_HIGH;
}


void serviceCurrentSense(Motor &motor) {
    const uint32_t nowUs = micros();

    // Sample at approximately 1 kHz
    if ((uint32_t)(nowUs - motor.csLastSampleUs) < 1000U) {
        return;
    }

    motor.csLastSampleUs = nowUs;

    const uint16_t raw =
        analogRead(motor.pins.currentSense);

    motor.csSampleSum += raw;
    ++motor.csSampleCount;

    // Calculate an average every 100 samples
    if (motor.csSampleCount >= 100) {
        const float averageRaw =
            static_cast<float>(motor.csSampleSum) /
            motor.csSampleCount;

        motor.csAverageRaw =
            static_cast<uint16_t>(averageRaw + 0.5f);

        motor.csAverageVolts =
            averageRaw * ADC_REF_V / ADC_MAX;

        motor.csSampleSum = 0;
        motor.csSampleCount = 0;
    }
}

CurrentSenseReading readMotorCurrent(const Motor &motor) {
    CurrentSenseReading reading = {};

    reading.raw = motor.csAverageRaw;
    reading.volts = motor.csAverageVolts;

    reading.valid =
        motor.state == MotionState::Extending ||
        motor.state == MotionState::Retracting;

    if (reading.valid) {
        reading.currentA =
            senseVoltageToMotorCurrent(reading.volts);
    }

    return reading;
}

}  // namespace tbl
