#pragma once

#include <Arduino.h>

#include "config_manager.h"

namespace maxsi {

class WifiManager {
 public:
  explicit WifiManager(ConfigManager& config);
  void begin();
  void loop();
  void applyConfiguration();
  bool connected() const;
  bool connecting() const;
  bool reconnectNeeded() const;
  bool reconnectDue(uint32_t now_ms) const;
  bool requestReconnect();
  bool accessPointActive() const;
  String accessPointSsid() const;

 private:
  void connect();
  bool scheduleConnect();
  static void connectTask(void* parameter);
  void startAccessPoint();
  void stopAccessPoint();
  void startMdns();
  void stopMdns();

  ConfigManager& config_;
  uint32_t last_attempt_ms_ = 0;
  uint32_t ap_stop_at_ms_ = 0;
  String ap_ssid_;
  String ap_password_;
  bool ap_active_ = false;
  bool mdns_active_ = false;
  volatile bool connecting_ = false;
};

}  // namespace maxsi

