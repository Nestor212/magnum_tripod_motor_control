#pragma once

#include <Arduino.h>

namespace tbl {

// ADS124S08 Precision, Low-Power, 24-Bit ADC
// Single-delta-sigma ADC with integrated PGA, oscillator, and reference

// Register definitions
enum class ADS124S08_Register : uint8_t {
  // Input Multiplexer Configuration
  INPMUX = 0x00,
  // PGA Configuration
  PGA = 0x01,
  // Data Rate Configuration
  DATARATE = 0x02,
  // Reference Configuration
  REF = 0x03,
  // IDAC Configuration
  IDAC = 0x04,
  // GPIOCON Configuration
  GPIOCON = 0x05,
  // General Purpose I/O Data
  GPIODAT = 0x06,
  // General Purpose I/O Direction
  GPIODIR = 0x07,
  // ADC2 Configuration
  ADC2CFG = 0x08,
  // ADC2 Offset Calibration
  ADC2OFC = 0x09,
  // ADC2 Gain Calibration
  ADC2GAIN = 0x0A,
  // ADC2 Data
  ADC2DATA = 0x0B,
  // ADC2 Reference
  ADC2REF = 0x0C,
  // ADC2 Trigger & Interrupt
  ADC2TRIG = 0x0D,
};

// Status Register bits
struct StatusRegister {
  bool ready;
  bool adc2_drdy;
  bool pgal_alm;
  bool pgah_alm;
  bool ref_alm;
  bool reserved;
  bool adc1_drdy;
  bool adc1_ovf;
};

struct ADC124S08Reading {
  int32_t raw;
  float volts;
  bool valid;
};

class ADS124S08 {
 public:
  ADS124S08() = default;

  void init(uint8_t cs_pin, uint8_t mosi_pin = 11, uint8_t miso_pin = 12, uint8_t clk_pin = 13);
  bool isReady();
  
  // Single-channel read
  ADC124S08Reading readChannel(uint8_t channel);
  
  // Multi-channel sequential read
  void startConversion();
  bool isConversionComplete();
  ADC124S08Reading getLastConversion();
  
  // Configuration
  void setInputMultiplexer(uint8_t positive_input, uint8_t negative_input);
  void setPGAGain(uint8_t gain);
  void setDataRate(uint8_t rate);
  void setReference(uint8_t ref_config);
  
  // Calibration
  void performOffsetCalibration();
  void performGainCalibration();
  
  // Status
  StatusRegister getStatus();
  
 private:
  uint8_t cs_pin_;
  uint32_t spi_frequency_;
  uint8_t last_channel_;
  int32_t last_reading_;
  
  uint8_t readRegister(ADS124S08_Register reg);
  void writeRegister(ADS124S08_Register reg, uint8_t value);
  int32_t readConversion();
  void sendCommand(uint8_t command);
};

extern ADS124S08 g_adc;

}  // namespace tbl
