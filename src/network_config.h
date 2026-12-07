#pragma once

#include <IPAddress.h>

namespace NetworkConfig {

constexpr uint16_t TCP_PORT = 5000;

// Change these values to match the local network and reserve the address
// outside the router's DHCP pool to avoid an IP conflict.
static const IPAddress IP(192, 168, 1, 70);
static const IPAddress GATEWAY(192, 168, 1, 1);
static const IPAddress SUBNET(255, 255, 255, 0);
static const IPAddress DNS(192, 168, 1, 1);

}  // namespace NetworkConfig
