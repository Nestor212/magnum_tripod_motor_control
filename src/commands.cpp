#include "commands.h"

#include <limits.h>
#include <stdlib.h>

#include "config.h"
#include "motor.h"
#include "network_config.h"
#include "network_interface.h"
#include "sequencer.h"
#include "settings.h"
#include "telemetry.h"

namespace tbl {

namespace {

String g_networkLines[NetworkInterface::CLIENT_COUNT];
bool g_clientWelcomed[NetworkInterface::CLIENT_COUNT] = {};

bool parseLongToken(const String &token, long &value) {
  if (token.length() == 0) {
    return false;
  }
  const char *start = token.c_str();
  char *end = nullptr;
  value = strtol(start, &end, 10);
  return end != start && *end == '\0';
}

void printHelp() {
  g_network.println("=== TRIPOD FORCE CONTROL ===");
  g_network.println("Force Commands (target lbs):");
  g_network.println("  F <actuator> <force_lbs>  -> Set target force (e.g., F A1 10.0)");
  g_network.println("  R <actuator>               -> Retract to zero (e.g., R B2)");
  g_network.println("  S                          -> Stop all motors");
  g_network.println("");
  g_network.println("Open-Loop PWM Commands (testing without load cells):");
  g_network.println("  PWM_EXT <actuator> <pwm>   -> Extend at PWM duty (0-255)");
  g_network.println("  PWM_RET <actuator> <pwm>   -> Retract at PWM duty (0-255)");
  g_network.println("  HOLD <actuator>            -> Hold position with brake force");
  g_network.println("");
  g_network.println("Status Commands:");
  g_network.println("  STATUS                   -> Report all actuator states");
  g_network.println("  DEBUG                    -> Toggle debug telemetry");
  g_network.println("  T <ms>                   -> Telemetry period (0 disables)");
  g_network.println("  ?                        -> Print status");
  g_network.println("  H                        -> Print this help");
  g_network.println("");
  g_network.println("Note: Serial debug output is controlled by DEBUG_ENABLED in config.h");
  g_network.println("Actuators: A1, A2, A3 (Tripod A), B1, B2, B3 (Tripod B)");
  g_network.print("IP: ");
  g_network.println(g_network.localIP());
}

uint8_t parseActuatorName(const String &name) {
  if (name == "A1") return 0;
  if (name == "A2") return 1;
  if (name == "A3") return 2;
  if (name == "B1") return 3;
  if (name == "B2") return 4;
  if (name == "B3") return 5;
  return 255;  // Invalid
}

void handleForceCommand(const String &line) {
  // F <actuator> <force_n>
  int space1 = line.indexOf(' ');
  int space2 = line.indexOf(' ', space1 + 1);
  
  if (space1 < 0 || space2 < 0) {
    g_network.println("ERR,Use F <actuator> <force_n>");
    return;
  }
  
  String actuatorName = line.substring(space1 + 1, space2);
  actuatorName.toUpperCase();
  uint8_t motorIndex = parseActuatorName(actuatorName);
  
  if (motorIndex >= MOTOR_COUNT) {
    g_network.println("ERR,Invalid actuator (use A1-A3, B1-B3)");
    return;
  }
  
  char *end = nullptr;
  String forceStr = line.substring(space2 + 1);
  float forceLbs = strtof(forceStr.c_str(), &end);
  
  if (end == forceStr.c_str() || (*end != '\0' && *end != ' ')) {
    g_network.println("ERR,Invalid force value");
    return;
  }
  
  if (!motorIsConfigured(g_motors[motorIndex])) {
    g_network.print("ERR,Actuator not configured: ");
    g_network.println(actuatorName);
    return;
  }
  
  if (forceLbs < 0.0f || forceLbs > MAX_FORCE_LBS) {
    g_network.print("ERR,Force out of range 0-");
    g_network.print(MAX_FORCE_LBS, 1);
    g_network.println("lbs");
    return;
  }
  
  setTargetForce(g_motors[motorIndex], forceLbs);
  g_network.print("OK,FORCE_SET,actuator=");
  g_network.print(actuatorName);
  g_network.print(",target_lbs=");
  g_network.println(forceLbs, 2);
}

void handleRetractCommand(const String &line) {
  // R <actuator>
  int space = line.indexOf(' ');
  if (space < 0) {
    g_network.println("ERR,Use R <actuator>");
    return;
  }
  
  String actuatorName = line.substring(space + 1);
  actuatorName.toUpperCase();
  uint8_t motorIndex = parseActuatorName(actuatorName);
  
  if (motorIndex >= MOTOR_COUNT) {
    g_network.println("ERR,Invalid actuator (use A1-A3, B1-B3)");
    return;
  }
  
  if (!motorIsConfigured(g_motors[motorIndex])) {
    g_network.print("ERR,Actuator not configured: ");
    g_network.println(actuatorName);
    return;
  }
  
  Motor &motor = g_motors[motorIndex];
  motor.state = MotionState::Retracting;
  motor.targetForceLbs = 0.0f;
  motor.hasTarget = true;
  motor.lastMotionMs = millis();
  applyMotionOutputs(motorIndex);
  
  g_network.print("OK,RETRACT,actuator=");
  g_network.println(actuatorName);
}

void handleStopCommand() {
  for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
    if (!motorIsConfigured(g_motors[i])) {
      continue;
    }
    stopMotion(i, "stop_command");
  }
  g_network.println("OK,STOP_ALL");
}

void handleStatusCommand() {
  for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
    printStatus(i);
  }
}

void handleHoldCommand(const String &line) {
  // HOLD <actuator>
  int space = line.indexOf(' ');
  if (space < 0) {
    g_network.println("ERR,Use HOLD <actuator>");
    return;
  }
  
  String actuatorName = line.substring(space + 1);
  actuatorName.toUpperCase();
  uint8_t motorIndex = parseActuatorName(actuatorName);
  
  if (motorIndex >= MOTOR_COUNT) {
    g_network.println("ERR,Invalid actuator (use A1-A3, B1-B3)");
    return;
  }
  
  if (!motorIsConfigured(g_motors[motorIndex])) {
    g_network.print("ERR,Actuator not configured: ");
    g_network.println(actuatorName);
    return;
  }
  
  Motor &motor = g_motors[motorIndex];
  motor.state = MotionState::Holding;
  motor.targetForceLbs = 0.0f;
  motor.hasTarget = false;
  motor.pwmDuty = HOLD_PWM;
  applyMotionOutputs(motorIndex);
  
  g_network.print("OK,HOLD,actuator=");
  g_network.println(actuatorName);
}

// Open-loop PWM commands for testing without force feedback
void handlePWMExtendCommand(const String &line) {
  // PWM_EXT <actuator> <pwm_duty> [duration_ms]
  // PWM_EXT A1 200 5000  -> Run A1 at PWM 200 for 5 seconds
  int space1 = line.indexOf(' ');
  int space2 = line.indexOf(' ', space1 + 1);
  
  if (space1 < 0 || space2 < 0) {
    g_network.println("ERR,Use PWM_EXT <actuator> <pwm_duty> [duration_ms]");
    return;
  }
  
  String actuatorName = line.substring(space1 + 1, space2);
  actuatorName.toUpperCase();
  uint8_t motorIndex = parseActuatorName(actuatorName);
  
  if (motorIndex >= MOTOR_COUNT) {
    g_network.println("ERR,Invalid actuator (use A1-A3, B1-B3)");
    return;
  }
  
  if (!motorIsConfigured(g_motors[motorIndex])) {
    g_network.print("ERR,Actuator not configured: ");
    g_network.println(actuatorName);
    return;
  }
  
  char *end = nullptr;
  String pwmStr = line.substring(space2 + 1);
  long pwmDuty = strtol(pwmStr.c_str(), &end, 10);
  
  if (end == pwmStr.c_str() || pwmDuty < 0 || pwmDuty > 255) {
    g_network.println("ERR,PWM duty must be 0-255");
    return;
  }
  
  Motor &motor = g_motors[motorIndex];
  motor.pwmDuty = static_cast<uint8_t>(pwmDuty);
  motor.state = MotionState::Extending;
  motor.targetForceLbs = 0.0f;  // No force target in open-loop
  motor.hasTarget = false;
  motor.lastMotionMs = millis();
  applyMotionOutputs(motorIndex);
  
  g_network.print("OK,PWM_EXT,actuator=");
  g_network.print(actuatorName);
  g_network.print(",pwm=");
  g_network.println(static_cast<int>(pwmDuty));
}

void handlePWMRetractCommand(const String &line) {
  // PWM_RET <actuator> <pwm_duty> [duration_ms]
  int space1 = line.indexOf(' ');
  int space2 = line.indexOf(' ', space1 + 1);
  
  if (space1 < 0 || space2 < 0) {
    g_network.println("ERR,Use PWM_RET <actuator> <pwm_duty> [duration_ms]");
    return;
  }
  
  String actuatorName = line.substring(space1 + 1, space2);
  actuatorName.toUpperCase();
  uint8_t motorIndex = parseActuatorName(actuatorName);
  
  if (motorIndex >= MOTOR_COUNT) {
    g_network.println("ERR,Invalid actuator (use A1-A3, B1-B3)");
    return;
  }
  
  if (!motorIsConfigured(g_motors[motorIndex])) {
    g_network.print("ERR,Actuator not configured: ");
    g_network.println(actuatorName);
    return;
  }
  
  char *end = nullptr;
  String pwmStr = line.substring(space2 + 1);
  long pwmDuty = strtol(pwmStr.c_str(), &end, 10);
  
  if (end == pwmStr.c_str() || pwmDuty < 0 || pwmDuty > 255) {
    g_network.println("ERR,PWM duty must be 0-255");
    return;
  }
  
  Motor &motor = g_motors[motorIndex];
  motor.pwmDuty = static_cast<uint8_t>(pwmDuty);
  motor.state = MotionState::Retracting;
  motor.targetForceLbs = 0.0f;  // No force target in open-loop
  motor.hasTarget = false;
  motor.lastMotionMs = millis();
  applyMotionOutputs(motorIndex);
  
  g_network.print("OK,PWM_RET,actuator=");
  g_network.print(actuatorName);
  g_network.print(",pwm=");
  g_network.println(static_cast<int>(pwmDuty));
}

}  // namespace

void handleCommand(const String &rawLine) {
  String line = rawLine;
  line.trim();
  line.toUpperCase();
  
  if (line.length() == 0) {
    return;
  }

  if (Serial.dtr()) {
    Serial.print("CMD,");
    Serial.println(line);
  }

  if (g_debugTelemetry) {
    g_network.print("DBG,CMD,");
    g_network.println(line);
  }

  // Check full command strings first (before checking single char)
  if (line.startsWith("STATUS")) {
    handleStatusCommand();
    return;
  }
  if (line.startsWith("PWM_EXT")) {
    handlePWMExtendCommand(line);
    return;
  }
  if (line.startsWith("PWM_RET")) {
    handlePWMRetractCommand(line);
    return;
  }
  if (line.startsWith("HOLD")) {
    handleHoldCommand(line);
    return;
  }

  // Now check single-character commands
  const char cmd = line[0];

  switch (cmd) {
    case 'F':
      handleForceCommand(line);
      break;
      
    case 'R':
      handleRetractCommand(line);
      break;
      
    case 'S':
      handleStopCommand();
      break;
      
    case 'P':
      g_network.println("ERR,Unknown PWM command (use PWM_EXT or PWM_RET)");
      break;
      
    case 'D':
      g_debugTelemetry = !g_debugTelemetry;
      g_network.print("OK,DEBUG=");
      g_network.println(g_debugTelemetry ? 1 : 0);
      break;
      
    case 'T': {
      long ms = 0;
      if (line.length() > 1) {
        char *end = nullptr;
        String msStr = line.substring(1);
        ms = strtol(msStr.c_str(), &end, 10);
        if (end == msStr.c_str() || ms < 0) {
          g_network.println("ERR,Use T <ms>");
          break;
        }
        g_streamEveryMs = static_cast<uint32_t>(ms);
      }
      g_network.print("OK,TELEMETRY_PERIOD=");
      g_network.println(g_streamEveryMs);
      break;
    }
      
    case '?':
      handleStatusCommand();
      break;
      
    case 'H':
      printHelp();
      break;
      
    default:
      g_network.println("ERR,Unknown command (send H for help)");
      break;
  }
}

void pollNetworkCommands() {
  for (uint8_t clientIndex = 0; clientIndex < NetworkInterface::CLIENT_COUNT; ++clientIndex) {
    if (!g_network.connected(clientIndex)) {
      if (g_clientWelcomed[clientIndex]) {
        // Client just disconnected
        if (Serial.dtr()) {
          Serial.print("CONN,Client ");
          Serial.print(clientIndex);
          Serial.println(" disconnected");
        }
      }
      g_clientWelcomed[clientIndex] = false;
      continue;
    }

    // Set this client as the output target for responses
    g_network.setOutputClient(clientIndex);

    if (!g_clientWelcomed[clientIndex]) {
      g_clientWelcomed[clientIndex] = true;
      if (Serial.dtr()) {
        Serial.print("CONN,Client ");
        Serial.print(clientIndex);
        Serial.println(" connected");
      }
      g_network.println("OK,WELCOME,firmware=tripod_force_control");
    }

    while (g_network.available(clientIndex)) {
      const char c = g_network.read(clientIndex);
      if (Serial.dtr()) {
        Serial.write(c);  // Echo received char to serial for debugging
      }
      if (c == '\n' || c == '\r') {
        if (g_networkLines[clientIndex].length() > 0) {
          if (Serial.dtr()) {
            Serial.print("CMD,");
            Serial.println(g_networkLines[clientIndex]);
          }
          handleCommand(g_networkLines[clientIndex]);
          g_networkLines[clientIndex] = "";
        }
      } else if (g_networkLines[clientIndex].length() < 128) {
        g_networkLines[clientIndex] += c;
      }
    }
  }
  
  // Clear output client after processing all clients
  g_network.setOutputClient(-1);
}

}  // namespace tbl
