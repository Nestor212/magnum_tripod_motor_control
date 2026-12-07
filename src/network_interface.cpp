#include "network_interface.h"

#include "network_config.h"
#include "config.h"

namespace {

// // Read the unique MAC address from IMXRT1062 fuse memory
// // PJRC programs each Teensy 4.1 with a unique MAC address in the fuse memory
// void readTeensyMacFromFuse(uint8_t *mac) {
//   uint32_t mac0 = IMXRTfuseRead(&HW_OCOTP_MAC0);
//   uint32_t mac1 = IMXRTfuseRead(&HW_OCOTP_MAC1);
  
//   mac[0] = (mac0 >> 24) & 0xFF;
//   mac[1] = (mac0 >> 16) & 0xFF;
//   mac[2] = (mac0 >> 8) & 0xFF;
//   mac[3] = (mac0 >> 0) & 0xFF;
//   mac[4] = (mac1 >> 8) & 0xFF;
//   mac[5] = (mac1 >> 0) & 0xFF;
// }

// // MAC address - read from fuse memory on startup
// uint8_t g_macAddress[6];

uint8_t g_macAddress[6] = {0x02, 0x54, 0x42, 0x4C, 0x00, 0x01};

}  // namespace

NetworkInterface::NetworkInterface() : server_(NetworkConfig::TCP_PORT), outputClient_(-1) {}

void NetworkInterface::begin() {
  // readTeensyMacFromFuse(g_macAddress);
  Ethernet.begin(g_macAddress, NetworkConfig::IP, NetworkConfig::DNS,
                 NetworkConfig::GATEWAY, NetworkConfig::SUBNET);
  server_.begin();
}

void NetworkInterface::poll() {
  for (uint8_t i = 0; i < CLIENT_COUNT; ++i) {
    if (clients_[i] && !clients_[i].connected()) {
      clients_[i].stop();
      clients_[i] = EthernetClient();
    }
  }

  while (true) {
    EthernetClient incoming = server_.accept();
    if (!incoming) {
      break;
    }

    bool accepted = false;
    for (uint8_t i = 0; i < CLIENT_COUNT; ++i) {
      if (!clients_[i]) {
        clients_[i] = incoming;
        accepted = true;
        break;
      }
    }
    if (!accepted) {
      incoming.stop();
    }
  }
}

bool NetworkInterface::connected(uint8_t clientIndex) {
  return clientIndex < CLIENT_COUNT && clients_[clientIndex] &&
         clients_[clientIndex].connected();
}

int NetworkInterface::available(uint8_t clientIndex) {
  return clientIndex < CLIENT_COUNT && connected(clientIndex)
             ? clients_[clientIndex].available()
             : 0;
}

int NetworkInterface::read(uint8_t clientIndex) {
  return clientIndex < CLIENT_COUNT && connected(clientIndex)
             ? clients_[clientIndex].read()
             : -1;
}

void NetworkInterface::setOutputClient(int8_t clientIndex) {
  flushOutput();
  outputClient_ = clientIndex >= 0 && clientIndex < CLIENT_COUNT ? clientIndex : -1;
}

IPAddress NetworkInterface::localIP() {
  return Ethernet.localIP();
}

size_t NetworkInterface::write(uint8_t value) {
  return write(&value, 1);
}

// Many small prints per line used to become many tiny TCP sends that stalled the
// control loop. Everything printed in one loop pass now goes out as one write.
size_t NetworkInterface::write(const uint8_t *buffer, size_t size) {
  for (size_t i = 0; i < size; ++i) {
    if (outputLength_ == OUTPUT_BUFFER_SIZE) {
      flushOutput();
    }
    outputBuffer_[outputLength_++] = buffer[i];
  }
  return size;
}

void NetworkInterface::flushOutput() {
  if (outputLength_ == 0) {
    return;
  }
  for (uint8_t i = 0; i < CLIENT_COUNT; ++i) {
    if (outputClient_ >= 0 && i != static_cast<uint8_t>(outputClient_)) {
      continue;
    }
    if (connected(i)) {
      clients_[i].write(outputBuffer_, outputLength_);
    }
  }
  outputLength_ = 0;
}
