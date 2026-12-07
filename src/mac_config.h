#pragma once

/**
 * MAC Address Configuration for Teensy Units
 * 
 * Each Teensy needs a unique MAC address when multiple units are on the same network.
 * Change the last octet (0x01) to 0x02, 0x03, etc. for each unit.
 * 
 * Format: 02:54:42:4C:00:XX
 *   - 02:54:42:4C:00 = Base (locally-administered, Teensy)
 *   - XX = Unit ID (01, 02, 03, ... 99)
 * 
 * Example for 3 units:
 *   Unit 1: {0x02, 0x54, 0x42, 0x4C, 0x00, 0x01}
 *   Unit 2: {0x02, 0x54, 0x42, 0x4C, 0x00, 0x02}
 *   Unit 3: {0x02, 0x54, 0x42, 0x4C, 0x00, 0x03}
 */

// Set this to match your Teensy's unit number (1-255)
// Change this value for each physical board
#define TEENSY_UNIT_ID 0x01

// MAC address array - derived from TEENSY_UNIT_ID
#define MAC_ADDRESS {0x02, 0x54, 0x42, 0x4C, 0x00, TEENSY_UNIT_ID}
