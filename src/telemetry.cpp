#include "telemetry.h"

#include "config.h"
#include "current_sense.h"
#include "motor.h"

namespace tbl {

uint32_t g_streamEveryMs = 1000;
uint32_t g_lastStreamMs = 0;
uint32_t g_lastDebugMs = 0;
bool g_debugTelemetry = false;
NetworkInterface g_network;

bool publishPositionReport(uint8_t motorIndex, const char *source) {
  Motor &motor = g_motors[motorIndex];
  if (motor.currentForceLbs == motor.lastReportedForceLbs) {
    return false;
  }
  const uint32_t nowMs = millis();
  if ((nowMs - motor.lastForceReportMs) < FORCE_REPORT_INTERVAL_MS) {
    return false;
  }
  motor.lastForceReportMs = nowMs;
  motor.lastReportedForceLbs = motor.currentForceLbs;
  
  g_network.print("FORCE,actuator=");
  g_network.print(getActuatorName(motorIndex));
  g_network.print(",force_lbs=");
  g_network.print(motor.currentForceLbs, 2);
  g_network.print(",target_lbs=");
  g_network.print(motor.targetForceLbs, 2);
  g_network.print(",state=");
  g_network.println(stateToText(motor.state));
  return true;
}

void printStatus(uint8_t motorIndex) {
    Motor &motor = g_motors[motorIndex];

    if (!motorIsConfigured(motor)) {
        return;
    }

    const CurrentSenseReading cs = readMotorCurrent(motor);

    g_network.print("STATUS,actuator=");
    g_network.print(getActuatorName(motorIndex));
    g_network.print(",state=");
    g_network.print(stateToText(motor.state));
    g_network.print(",force_lbs=");
    g_network.print(motor.currentForceLbs, 2);
    g_network.print(",target_lbs=");
    g_network.print(motor.targetForceLbs, 2);
    g_network.print(",pwm=");
    g_network.print(motor.pwmDuty);
    g_network.print(",sel0=");
    g_network.print(motor.sel0 ? 1 : 0);

    if (cs.valid) {
        g_network.print(",current_a=");
        g_network.print(cs.currentA, 4);
    }

    g_network.print(",motor_id=");
    g_network.println(motorIndex + 1);
}

void printDebug(uint8_t motorIndex, const char *tag) {
    if (!g_debugTelemetry) {
        return;
    }

    Motor &motor = g_motors[motorIndex];

    if (!motorIsConfigured(motor)) {
        return;
    }

    const CurrentSenseReading cs = readMotorCurrent(motor);

    g_network.print("DBG,");
    g_network.print(tag);
    g_network.print(",actuator=");
    g_network.print(getActuatorName(motorIndex));
    g_network.print(",state=");
    g_network.print(stateToText(motor.state));
    g_network.print(",pwm=");
    g_network.print(motor.pwmDuty);
    g_network.print(",sel0=");
    g_network.print(motor.sel0 ? 1 : 0);
    g_network.print(",force_lbs=");
    g_network.print(motor.currentForceLbs, 2);
    g_network.print(",target_lbs=");
    g_network.print(motor.targetForceLbs, 2);
    g_network.print(",cs_raw=");
    g_network.print(cs.raw);
    g_network.print(",cs_v=");
    g_network.print(cs.volts, 4);

    if (cs.valid) {
        g_network.print(",current_a=");
        g_network.print(cs.currentA, 4);
    }

    g_network.print(",motor_id=");
    g_network.println(motorIndex + 1);
}

}  // namespace tbl
