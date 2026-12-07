#pragma once

#include <Arduino.h>

namespace tbl {

// ============================================================================
// DEBUG CONFIGURATION
// ============================================================================
// Set to true to enable Serial debug output during setup() and loop()
constexpr bool DEBUG_ENABLED = false;  // Change to true for debug output

// Debug macro - only prints if DEBUG_ENABLED is true
#define DEBUG_PRINT(x)     do { if (tbl::DEBUG_ENABLED) Serial.print(x); } while (0)
#define DEBUG_PRINTLN(x)   do { if (tbl::DEBUG_ENABLED) Serial.println(x); } while (0)
#define DEBUG_PRINTF(fmt, ...) \
    do { \
        if (tbl::DEBUG_ENABLED) { \
            char buf[256]; \
            snprintf(buf, sizeof(buf), fmt, __VA_ARGS__); \
            Serial.print(buf); \
        } \
    } while (0)

// ============================================================================
// TRIPOD LINEAR ACTUATOR SYSTEM
// ============================================================================
// 2 tripods with 3 linear actuators each (120° apart)
// Naming: a1, a2, a3 (tripod A), b1, b2, b3 (tripod B)
// Position controlled via force feedback from load cells on ADS124S08 ADC

constexpr uint8_t MOTOR_COUNT = 6;  // 3 actuators per tripod × 2 tripods

// Tripod and actuator indices
// NOTE: Don't use B1, B2, B3 as enum names - Arduino's binary.h defines these as macros
// Use different names
enum class ActuatorIndex : uint8_t {
  TripodA_Leg1 = 0,  // A1
  TripodA_Leg2 = 1,  // A2
  TripodA_Leg3 = 2,  // A3
  TripodB_Leg1 = 3,  // B1
  TripodB_Leg2 = 4,  // B2
  TripodB_Leg3 = 5,  // B3
};

constexpr uint8_t TRIPOD_A_INDICES[3] = {0, 1, 2};  // a1, a2, a3
constexpr uint8_t TRIPOD_B_INDICES[3] = {3, 4, 5};  // b1, b2, b3

// ============================================================================
// TUNABLE SETTINGS - adjust these for the real assembly
// ============================================================================

// Force Control (Load Cell Feedback)
// Target: 10 lbs
constexpr float TARGET_FORCE_LBS = 10.0f;              // target force per actuator (lbs)
constexpr float FORCE_TOLERANCE_LBS = 0.5f;            // acceptable force error (±0.5 lbs)
constexpr float MAX_EXTENSION_INCHES = 6.0f;           // maximum mechanical travel
constexpr float MAX_FORCE_LBS = 20.0f;                 // safety limit: emergency stop if exceeded (lbs)
constexpr float FORCE_MEASUREMENT_DEADBAND = 0.1f;     // ignore force changes smaller than this (lbs)

// Motor control
constexpr uint8_t EXTEND_PWM = 200;                    // PWM duty (0-255) for extending
constexpr uint8_t RETRACT_PWM = 50;                    // PWM duty (0-255) for retracting
constexpr uint8_t HOLD_PWM = 100;                      // PWM duty (0-255) for holding force

// No synchronization: each leg is independent
constexpr bool TRIPOD_SYNC_ENABLED = false;
constexpr bool DUAL_TRIPOD_SYNC_ENABLED = false;

// Network
constexpr uint32_t POSITION_REPORT_INTERVAL_MS = 50;   // max rate of position reports
constexpr uint32_t FORCE_REPORT_INTERVAL_MS = 50;      // max rate of force reports

// Fault detection
constexpr uint32_t EXTEND_TIMEOUT_MS = 5000;           // stop extending after this with no force increase
constexpr uint32_t RETRACT_TIMEOUT_MS = 3000;          // stop retracting after this duration
constexpr uint32_t FORCE_RAMP_TIMEOUT_MS = 10000;      // max time to reach target force

// Position calibration (force-only mode, not used)
constexpr float ADC_EXTENSION_PER_VOLT = 0.5f;         // placeholder for future LVDT support
// ============================================================================

constexpr uint8_t PIN_NOT_ASSIGNED = 255;

struct MotorPins {
  uint8_t sel0;
  uint8_t ina;
  uint8_t inb;
  uint8_t pwm;
  uint8_t currentSense;
};

constexpr MotorPins MOTOR_PINS[MOTOR_COUNT] = {
    { 0,  1,  2,  3, A7 },  // A1
    // { 5,  6,  7,  8, A6 },  // A2
    // { 9, 10, 11, 12, A5 },  // A3
    
    { 5,  6,  7,  8, A5 },  // A2
    { 9, 10, 11, 12, A3 },  // A3
    
    {29, 30, 31, 32, A4 },  // B1
    {40, 39, 38, 37, A6 },  // B2, should be A3
    {36, 35, 34, 33, A2 }  // B3
};

// ============================================================================
// ADS124S08 Load Cell Configuration
// ============================================================================
// 6 load cells (1 per actuator), each using 2 ADC channels for redundancy/differential measurement
// Channels 0-1: A1, Channels 2-3: A2, Channels 4-5: A3
// Channels 6-7: B1, Channels 8-9: B2, Channels 10-11: B3

constexpr uint8_t LOAD_CELL_CHANNELS[MOTOR_COUNT][2] = {
    {0, 1},    // A1
    {2, 3},    // A2
    {4, 5},    // A3
    {6, 7},    // B1
    {8, 9},    // B2
    {10, 11},  // B3
};

// Load cell specifications
constexpr float LOAD_CELL_SENSITIVITY_MV_PER_V = 1.5f;  // 1.5 mV/V at rated load
constexpr float LOAD_CELL_ZERO_OUTPUT_MV = 0.1f;        // zero output offset (mV)
constexpr float LOAD_CELL_EXCITATION_V = 3.3f;          // excitation voltage (3.3V)
constexpr float LOAD_CELL_RATED_CAPACITY_LBS = 110.23f; // rated capacity in lbs (50 kg)

// Convert load cell output to force
// Output (mV) = Excitation (V) × Sensitivity (mV/V) × (Force / Rated Capacity)
// Force (lbs) = ((ADC_Voltage - Offset) / (Excitation × Sensitivity)) × Rated Capacity
constexpr float LOAD_CELL_MV_TO_LBS_SCALE = 
    LOAD_CELL_RATED_CAPACITY_LBS / (LOAD_CELL_EXCITATION_V * LOAD_CELL_SENSITIVITY_MV_PER_V * 1000.0f);

// ============================================================================
// ADC Configuration
// ============================================================================
constexpr uint32_t ADC_MAX = 8388607;             // 24-bit ADC max value
constexpr float ADC_REF_V = 3.3f;                 // ADS124S08 reference voltage
constexpr uint8_t ADC_PGA_GAIN = 1;               // Programmable Gain Amplifier setting
constexpr uint8_t ADC_DATA_RATE = 20;             // SPS (samples per second): 20, 45, 90, 175, 330, 600, 1200

// ADC sample averaging for force readings
constexpr uint8_t FORCE_SAMPLE_COUNT = 8;

constexpr uint32_t DEBUG_EVERY_MS = 1000;
constexpr uint32_t NETWORK_POLL_INTERVAL_US = 1000;

// ============================================================================
// Helper functions for actuator grouping
// ============================================================================
inline uint8_t getTripodIndex(uint8_t actuatorIndex) {
  return actuatorIndex < 3 ? 0 : 1;  // 0=tripod A, 1=tripod B
}

inline uint8_t getLegIndex(uint8_t actuatorIndex) {
  return actuatorIndex % 3;  // 0, 1, or 2
}

}  // namespace tbl

