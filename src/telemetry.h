#pragma once

#include <Arduino.h>

#include "network_interface.h"

namespace tbl {

extern uint32_t g_streamEveryMs;
extern uint32_t g_lastStreamMs;
extern uint32_t g_lastDebugMs;
extern bool g_debugTelemetry;
extern NetworkInterface g_network;

bool publishPositionReport(uint8_t motorIndex, const char *source);
void printStatus(uint8_t motorIndex);
void printDebug(uint8_t motorIndex, const char *tag);

}  // namespace tbl
