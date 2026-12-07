#pragma once

#include <NativeEthernet.h>
#include <Print.h>

class NetworkInterface : public Print {
 public:
  static constexpr uint8_t CLIENT_COUNT = 4;

  NetworkInterface();

  void begin();
  void poll();
  bool connected(uint8_t clientIndex);
  int available(uint8_t clientIndex);
  int read(uint8_t clientIndex);
  void setOutputClient(int8_t clientIndex);
  IPAddress localIP();

  size_t write(uint8_t value) override;
  size_t write(const uint8_t *buffer, size_t size) override;

  // Output is batched; call once per loop (and it is called when the target client changes).
  void flushOutput();

 private:
  static constexpr size_t OUTPUT_BUFFER_SIZE = 1024;

  EthernetServer server_;
  EthernetClient clients_[CLIENT_COUNT];
  int8_t outputClient_;
  uint8_t outputBuffer_[OUTPUT_BUFFER_SIZE];
  size_t outputLength_ = 0;
};
