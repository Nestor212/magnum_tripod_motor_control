#pragma once

#include <Arduino.h>

namespace tbl {

void handleCommand(const String &rawLine);
void pollNetworkCommands();

}  // namespace tbl
