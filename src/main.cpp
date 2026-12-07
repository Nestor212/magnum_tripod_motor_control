#include <Arduino.h>

#include "ads124s08.h"
#include "commands.h"
#include "config.h"
#include "current_sense.h"
#include "motor.h"
#include "network_config.h"
#include "network_interface.h"
#include "sequencer.h"
#include "settings.h"
#include "telemetry.h"

using namespace tbl;

void setup() {
  Serial.begin(115200);
  delay(5000);
  DEBUG_PRINTLN("\n=== TRIPOD FORCE CONTROL SYSTEM ===");
  DEBUG_PRINTLN("Initializing...");
  
  analogWriteResolution(8);
  analogReadResolution(12);
  analogReadAveraging(1);
  
  loadSettings();

  // Initialize ADC
  g_adc.init(10);  // CS pin
  DEBUG_PRINTLN("  ADS124S08 ADC initialized");

  DEBUG_PRINTF("  Configuring %d actuators\n", MOTOR_COUNT);
  for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
    Motor &motor = g_motors[i];
    motor.pwmDuty = EXTEND_PWM;
    if (!motorIsConfigured(motor)) {
      continue;
    }

    DEBUG_PRINTF("    %s: sel0=%d, ina=%d, inb=%d, pwm=%d\n",
                 getActuatorName(i), motor.pins.sel0, motor.pins.ina,
                 motor.pins.inb, motor.pins.pwm);
    
    pinMode(motor.pins.sel0, OUTPUT);
    pinMode(motor.pins.ina, OUTPUT);
    pinMode(motor.pins.inb, OUTPUT);
    pinMode(motor.pins.pwm, OUTPUT);
    if (motor.pins.currentSense != PIN_NOT_ASSIGNED) {
      pinMode(motor.pins.currentSense, INPUT);
    }
    
    motor.state = MotionState::Stop;
    applyMotionOutputs(i);
    motor.lastMotionMs = millis();
  }

  g_network.begin();
  DEBUG_PRINT("  Network ready. IP: ");
  DEBUG_PRINTLN(g_network.localIP());
  DEBUG_PRINTLN("Ready.");
}

void loop() {
  static uint32_t lastNetworkPollUs = 0;
  
  g_network.poll();
  
  const uint32_t pollNowUs = micros();
  if ((pollNowUs - lastNetworkPollUs) >= NETWORK_POLL_INTERVAL_US) {
    lastNetworkPollUs = pollNowUs;
    pollNetworkCommands();
  }

  for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
    if (!motorIsConfigured(g_motors[i])) {
      continue;
    }
    serviceCurrentSense(g_motors[i]);
  }

  // Read ADC and update force readings
  for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
    if (!motorIsConfigured(g_motors[i])) {
      continue;
    }
    Motor &motor = g_motors[i];
    updateForceReading(motor, motor.currentForceLbs);
  }

  const uint32_t now = millis();
  
  for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
    Motor &motor = g_motors[i];
    if (!motorIsConfigured(motor)) {
      continue;
    }

    if (motor.state == MotionState::Stop) {
      motor.csPeakRaw = 0;
      motor.wasMoving = false;
    } else {
      if (!motor.wasMoving) {
        motor.wasMoving = true;
        motor.moveStartMs = now;
        DEBUG_PRINTF("[%lu ms] Actuator %s starting move\n", now, getActuatorName(i));
      }
      motor.csPeakRaw = max(motor.csPeakRaw, motor.csAverageRaw);
    }

    // Check for target force reached
    if (motor.hasTarget && motor.state == MotionState::Extending) {
      const bool reached = motor.currentForceLbs >= (motor.targetForceLbs - FORCE_TOLERANCE_LBS);
      if (reached) {
        DEBUG_PRINTF("[%lu ms] Actuator %s reached target force (%.1f lbs >= %.1f lbs)\n", 
                     now, getActuatorName(i), motor.currentForceLbs, 
                     motor.targetForceLbs - FORCE_TOLERANCE_LBS);
        motor.state = MotionState::Holding;
        applyMotionOutputs(i);
      }
    }

    // Stall detection: extend timeout
    if (motor.hasTarget && motor.state == MotionState::Extending) {
      if ((now - motor.lastMotionMs) >= EXTEND_TIMEOUT_MS && !motor.forceRampingUp) {
        DEBUG_PRINTF("[%lu ms] Actuator %s stall: extend timeout\n", 
                     now, getActuatorName(i));
        reportStall(i, "extend_timeout", now);
        stopMotion(i, "extend_stall");
      }
    }

    // Stall detection: retract timeout
    if (motor.hasTarget && motor.state == MotionState::Retracting) {
      if ((now - motor.lastMotionMs) >= RETRACT_TIMEOUT_MS) {
        DEBUG_PRINTF("[%lu ms] Actuator %s stall: retract timeout\n", 
                     now, getActuatorName(i));
        reportStall(i, "retract_timeout", now);
        stopMotion(i, "retract_stall");
      }
    }
  }

  static uint32_t lastDiagMs = 0;
  static uint32_t maxLoopUs = 0;
  static uint32_t lastLoopUs = micros();
  const uint32_t loopNowUs = micros();
  maxLoopUs = max(maxLoopUs, loopNowUs - lastLoopUs);
  lastLoopUs = loopNowUs;
  
  // High-frequency diagnostics for active motors (debugTelemetry mode)
  if (g_debugTelemetry && Serial.dtr() && (now - lastDiagMs) >= 100) {
    lastDiagMs = now;
    for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
      const Motor &m = g_motors[i];
      if (m.state == MotionState::Stop) {
        continue;
      }
      Serial.print("DIAG,actuator=");
      Serial.print(getActuatorName(i));
      Serial.print(",force_lbs=");
      Serial.print(m.currentForceLbs, 2);
      Serial.print(",target_lbs=");
      Serial.print(m.targetForceLbs, 2);
      Serial.print(",state=");
      Serial.print(stateToText(m.state));
      Serial.print(",idle_ms=");
      Serial.print(now - m.lastMotionMs);
      Serial.print(",cs_raw=");
      Serial.print(m.csAverageRaw);
      Serial.print(",pwm=");
      Serial.print(m.pwmDuty);
      Serial.print(",hasTarget=");
      Serial.print(m.hasTarget ? 1 : 0);
      Serial.print(",max_loop_us=");
      Serial.println(maxLoopUs);
    }
    maxLoopUs = 0;
  }

  // Periodic status streaming
  if (g_streamEveryMs > 0 && (now - g_lastStreamMs) >= g_streamEveryMs) {
    g_lastStreamMs = now;
    for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
      printStatus(i);
    }
  }

  // Periodic debug messages
  if ((now - g_lastDebugMs) >= DEBUG_EVERY_MS) {
    g_lastDebugMs = now;
    for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
      printDebug(i, "heartbeat");
    }
  }

  g_network.flushOutput();
}
