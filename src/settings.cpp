#include "settings.h"

#include <EEPROM.h>

#include "config.h"
#include "telemetry.h"

namespace tbl {

namespace {

constexpr uint32_t SETTINGS_MAGIC = 0x54524154;  // "TRAT" (tripod actuator)
constexpr int SETTINGS_ADDRESS = 0;

struct StoredSettings {
  uint32_t magic;
  uint8_t reserved[12];
};

void saveSettings() {
  const StoredSettings stored = {SETTINGS_MAGIC, {}};
  EEPROM.put(SETTINGS_ADDRESS, stored);
}

}  // namespace

void loadSettings() {
  StoredSettings stored;
  EEPROM.get(SETTINGS_ADDRESS, stored);
  if (stored.magic != SETTINGS_MAGIC) {
    saveSettings();
  }
}

void printSettings() {
  g_network.println("CFG,tripod_force_control");
}

}  // namespace tbl
