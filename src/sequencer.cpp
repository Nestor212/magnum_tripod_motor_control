#include "sequencer.h"

#include "config.h"
#include "motor.h"
#include "network_interface.h"
#include "telemetry.h"

namespace tbl {

Sequence g_sequence = Sequence::Idle;
uint32_t g_sequenceStepStartMs = 0;
Sequence g_singleStepEndState = Sequence::Fault;

const char *sequenceToText(Sequence seq) {
  switch (seq) {
    case Sequence::Idle:
      return "IDLE";
    case Sequence::Fault:
      return "FAULT";
    default:
      return "UNKNOWN";
  }
}

bool sequenceActive() {
  return g_sequence != Sequence::Idle && g_sequence != Sequence::Fault;
}

void reportSequence() {
  g_network.print("SEQ,");
  g_network.println(sequenceToText(g_sequence));
}

void enterSequence(Sequence next) {
  g_sequence = next;
  g_sequenceStepStartMs = millis();
}

void stopAllMotors(const char *reason) {
  for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
    if (motorIsConfigured(g_motors[i])) {
      stopMotion(i, reason);
    }
  }
}

void cancelSequence(const char *reason) {
  if (sequenceActive()) {
    stopAllMotors(reason);
    g_sequence = Sequence::Idle;
  }
}

void failSequence(const char *reason) {
  stopAllMotors(reason);
  g_sequence = Sequence::Fault;
  g_network.print("ERR,SEQUENCE_FAULT,");
  g_network.println(reason);
}

void serviceSequence() {
  // Sequencer not used in force-based system; kept minimal for future extension
}

}  // namespace tbl
