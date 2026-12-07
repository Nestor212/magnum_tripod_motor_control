#pragma once

#include <Arduino.h>

#include "config.h"

namespace tbl {

enum class MotionState : uint8_t {
  Stop = 0,
  Extending,
  Retracting,
  Holding,
};

struct Motor {
  explicit Motor(MotorPins configuredPins) : pins(configuredPins) {}

  MotorPins pins;
  MotionState state = MotionState::Stop;
  uint8_t pwmDuty = 200;
  float speedScale = 1.0f;
  bool sel0 = false;
  
  // Force feedback (primary control)
  float currentForceLbs = 0.0f;         // current load cell reading (lbs)
  float targetForceLbs = 0.0f;          // target force (lbs)
  float lastReportedForceLbs = -999.0f; // force at last report
  uint32_t lastForceReportMs = 0;
  
  // Control state
  uint32_t lastMotionMs = 0;
  bool hasTarget = false;
  bool forceRampingUp = false;          // tracking if force is increasing toward target

  // Current sense (motor health monitoring)
  uint32_t csSampleSum = 0;
  uint16_t csSampleCount = 0;
  uint32_t csLastSampleUs = 0;

  float csAverageVolts = 0.0f;
  uint16_t csAverageRaw = 0;
  uint16_t csPeakRaw = 0;
  bool wasMoving = false;
  uint32_t moveStartMs = 0;
};

extern Motor g_motors[MOTOR_COUNT];

bool motorIsConfigured(const Motor &motor);
const char *stateToText(MotionState state);
const char *getActuatorName(uint8_t motorIndex);
void updateForceReading(Motor &motor, float forceLbs);
void setTargetForce(Motor &motor, float forceLbs);
void zeroForce(Motor &motor);
void setMotorOutputsToStop(Motor &motor);
bool applyMotionOutputs(uint8_t motorIndex);
void reportStall(uint8_t motorIndex, const char *kind, uint32_t now);
void stopMotion(uint8_t motorIndex, const char *reason);
bool prepareTarget(uint8_t motorIndex);

}  // namespace tbl
