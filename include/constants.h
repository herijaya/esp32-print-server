#pragma once

#include <Arduino.h>

namespace maxsi {

constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kWifiConnectTimeoutMs = 20000;
constexpr uint32_t kWifiReconnectIntervalMs = 30000;
constexpr uint32_t kBluetoothReconnectIntervalMs = 40000;
constexpr uint32_t kSetupApGracePeriodMs = 60000;
constexpr uint32_t kClientIdleTimeoutMs = 60000;
constexpr size_t kPrintBufferSize = 1024;
constexpr size_t kPendingPrintJobCapacity = 3;

}  // namespace maxsi

