#pragma once

#include <Arduino.h>

#include "motor.h"

namespace tbl {

// Sequence management for force-based tripod actuator system.
// In this application, force control replaces position-based sequencing.
// Sequences are minimal; most motion is commanded directly via force/PWM.
enum class Sequence : uint8_t {
  Idle = 0,
  Fault,
};

extern Sequence g_sequence;
extern uint32_t g_sequenceStepStartMs;
extern Sequence g_singleStepEndState;

const char *sequenceToText(Sequence seq);
bool sequenceActive();
void reportSequence();
void enterSequence(Sequence next);
void stopAllMotors(const char *reason);
void cancelSequence(const char *reason);
void failSequence(const char *reason);
void serviceSequence();

}  // namespace tbl
