#pragma once

#include <Arduino.h>
#include <BluetoothSerial.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <vector>

#include "config_manager.h"

namespace maxsi {

class BluetoothManager {
 public:
  struct DeviceInfo {
    String name;
    String mac;
    int8_t rssi;
  };

  explicit BluetoothManager(ConfigManager& config);
  bool begin();
  void loop();
  bool connected();
  size_t write(const uint8_t* data, size_t length);
  void applyConfiguration();
  bool startScan();
  bool scanning() const;
  bool connecting() const;
  std::vector<DeviceInfo> scanResults() const;

 private:
  bool connectPrinter();
  bool scheduleConnect();
  static void connectTask(void* parameter);
  void addScanResult(const BluetoothSerial::DiscoveryResult& result);

  ConfigManager& config_;
  BluetoothSerial bluetooth_;
  uint32_t last_attempt_ms_ = 0;
  uint32_t scan_started_ms_ = 0;
  bool initialized_ = false;
  volatile bool scanning_ = false;
  volatile bool connecting_ = false;
  SemaphoreHandle_t scan_mutex_ = nullptr;
  std::vector<DeviceInfo> scan_results_;
};

}  // namespace maxsi

