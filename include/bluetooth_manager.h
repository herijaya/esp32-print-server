#pragma once

#include <Arduino.h>
#include <freertos/event_groups.h>
#include <freertos/semphr.h>
#include <vector>

#include "esp_gap_bt_api.h"
#include "esp_spp_api.h"
#include "config_manager.h"

namespace maxsi {

class BluetoothManager {
 public:
  struct DeviceInfo { String name; String mac; int8_t rssi; };

  explicit BluetoothManager(ConfigManager& config);
  bool begin();
  void loop();
  bool connected() const;
  size_t write(const uint8_t* data, size_t length);
  void flush();
  void applyConfiguration();
  bool startScan();
  bool scanning() const;
  bool connecting() const;
  bool reconnectNeeded() const;
  bool reconnectDue(uint32_t now_ms) const;
  bool requestReconnect();
  std::vector<DeviceInfo> scanResults() const;

 private:
  static constexpr EventBits_t kSppReadyBit = BIT0;
  static constexpr EventBits_t kWriteDoneBit = BIT1;
  static constexpr EventBits_t kDisconnectedBit = BIT2;
  static constexpr EventBits_t kWritableBit = BIT3;

  static BluetoothManager* instance_;
  static void gapCallback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t* param);
  static void sppCallback(esp_spp_cb_event_t event, esp_spp_cb_param_t* param);
  bool scheduleConnect();
  void connectionFailed(const char* reason);
  void disconnectForRecovery(const char* reason);
  void handleGapEvent(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t* param);
  void handleSppEvent(esp_spp_cb_event_t event, esp_spp_cb_param_t* param);
  void addScanResult(const esp_bt_gap_cb_param_t::disc_res_param& result);
  void configureLegacyPin();

  ConfigManager& config_;
  uint32_t last_attempt_ms_ = 0;
  uint32_t connect_started_ms_ = 0;
  uint32_t spp_handle_ = 0;
  esp_bd_addr_t target_address_ = {};
  char pin_[17] = {};
  volatile bool initialized_ = false;
  volatile bool connected_ = false;
  volatile bool scanning_ = false;
  volatile bool connecting_ = false;
  EventGroupHandle_t events_ = nullptr;
  SemaphoreHandle_t scan_mutex_ = nullptr;
  SemaphoreHandle_t write_mutex_ = nullptr;
  std::vector<DeviceInfo> scan_results_;
};

}  // namespace maxsi
