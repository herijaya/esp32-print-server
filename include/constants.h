#pragma once

#include <Arduino.h>

namespace maxsi {

constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kWifiConnectTimeoutMs = 20000;
constexpr uint32_t kReconnectIntervalMs = 35000;
constexpr uint32_t kSetupApGracePeriodMs = 60000;
constexpr uint32_t kClientIdleTimeoutMs = 60000;
constexpr size_t kPrintBufferSize = 1024;

}  // namespace maxsi

