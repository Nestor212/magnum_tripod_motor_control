#include "motor.h"

#include "telemetry.h"

namespace tbl {

Motor g_motors[MOTOR_COUNT] = {
    Motor(MOTOR_PINS[0]),
    Motor(MOTOR_PINS[1]),
    Motor(MOTOR_PINS[2]),
    Motor(MOTOR_PINS[3]),
    Motor(MOTOR_PINS[4]),
    Motor(MOTOR_PINS[5]),
};

bool motorIsConfigured(const Motor &motor) {
  return motor.pins.sel0 != PIN_NOT_ASSIGNED &&
         motor.pins.ina != PIN_NOT_ASSIGNED &&
         motor.pins.inb != PIN_NOT_ASSIGNED &&
         motor.pins.pwm != PIN_NOT_ASSIGNED;
}

const char *stateToText(MotionState state) {
  switch (state) {
    case MotionState::Extending:
      return "EXTENDING";
    case MotionState::Retracting:
      return "RETRACTING";
    case MotionState::Holding:
      return "HOLDING";
    default:
      return "STOP";
  }
}

void updateForceReading(Motor &motor, float forceLbs) {
  motor.currentForceLbs = forceLbs;
  
  // Check if we're ramping up toward target
  if (motor.state == MotionState::Extending && motor.targetForceLbs > 0.0f) {
    motor.forceRampingUp = (forceLbs < motor.targetForceLbs - FORCE_MEASUREMENT_DEADBAND);
  } else {
    motor.forceRampingUp = false;
  }
  
  // Safety: emergency stop if force exceeds maximum
  if (forceLbs > MAX_FORCE_LBS) {
    uint8_t motorIndex = &motor - &g_motors[0];
    stopMotion(motorIndex, "force_limit_exceeded");
  }
}

void setTargetForce(Motor &motor, float forceLbs) {
  motor.targetForceLbs = forceLbs;
  motor.hasTarget = (forceLbs > 0.0f);
  if (motor.hasTarget) {
    motor.state = MotionState::Extending;
    motor.lastMotionMs = millis();
  }
}

void zeroForce(Motor &motor) {
  motor.currentForceLbs = 0.0f;
  motor.targetForceLbs = 0.0f;
  motor.hasTarget = false;
}

void setMotorOutputsToStop(Motor &motor) {
  motor.speedScale = 1.0f;
  digitalWrite(motor.pins.ina, LOW);
  digitalWrite(motor.pins.inb, LOW);
  motor.sel0 = false;
  digitalWrite(motor.pins.sel0, LOW);
  analogWrite(motor.pins.pwm, 0);
}

bool applyMotionOutputs(uint8_t motorIndex) {
    Motor &motor = g_motors[motorIndex];
    const uint8_t duty = static_cast<uint8_t>(motor.pwmDuty * motor.speedScale);

    if (!motorIsConfigured(motor)) {
        return false;
    }

    switch (motor.state) {
        case MotionState::Extending:
            motor.sel0 = true;
            digitalWrite(motor.pins.sel0, HIGH);
            analogWrite(motor.pins.pwm, duty);
            digitalWrite(motor.pins.ina, HIGH);
            digitalWrite(motor.pins.inb, LOW);
            break;

        case MotionState::Retracting:
            motor.sel0 = false;
            digitalWrite(motor.pins.sel0, LOW);
            analogWrite(motor.pins.pwm, duty);
            digitalWrite(motor.pins.ina, LOW);
            digitalWrite(motor.pins.inb, HIGH);
            break;

        case MotionState::Holding:
            motor.sel0 = false;
            digitalWrite(motor.pins.sel0, LOW);
            analogWrite(motor.pins.pwm, HOLD_PWM);
            digitalWrite(motor.pins.ina, HIGH);
            digitalWrite(motor.pins.inb, HIGH);
            break;

        case MotionState::Stop:
        default:
            setMotorOutputsToStop(motor);
            break;
    }

    return true;
}

void reportStall(uint8_t motorIndex, const char *kind, uint32_t now) {
  const Motor &motor = g_motors[motorIndex];
  char line[240];
  snprintf(line, sizeof(line),
           "STALL,actuator=%s,kind=%s,moved_ms=%lu,"
           "force_lbs=%.2f,target_lbs=%.2f,cs_peak=%u,"
           "pwm=%u,ina=%d,inb=%d,sel0=%d",
           getActuatorName(motorIndex), kind, static_cast<unsigned long>(now - motor.moveStartMs),
           motor.currentForceLbs, motor.targetForceLbs, motor.csPeakRaw,
           motor.pwmDuty, digitalRead(motor.pins.ina), digitalRead(motor.pins.inb),
           digitalRead(motor.pins.sel0));
  g_network.println(line);
  if (Serial.dtr()) {
    Serial.println(line);
  }
}

void stopMotion(uint8_t motorIndex, const char *reason) {
  Motor &motor = g_motors[motorIndex];
  motor.hasTarget = false;
  if (motor.state == MotionState::Stop) {
    return;
  }

  if (Serial.dtr()) {
    Serial.print("[STOP] Actuator ");
    Serial.print(getActuatorName(motorIndex));
    Serial.print(" stopped: ");
    Serial.println(reason);
  }

  motor.state = MotionState::Stop;
  applyMotionOutputs(motorIndex);
  g_network.print("OK,STOP,motor=");
  g_network.print(motorIndex + 1);
  g_network.print(',');
  g_network.println(reason);
  printDebug(motorIndex, reason);
}

bool prepareTarget(uint8_t motorIndex) {
  if (!motorIsConfigured(g_motors[motorIndex])) {
    g_network.print("ERR,MOTOR_NOT_CONFIGURED,");
    g_network.println(motorIndex + 1);
    return false;
  }
  return true;
}

const char *getActuatorName(uint8_t actuatorIndex) {
  static const char* names[] = {"A1", "A2", "A3", "B1", "B2", "B3"};
  return actuatorIndex < MOTOR_COUNT ? names[actuatorIndex] : "??";
}

}  // namespace tbl
