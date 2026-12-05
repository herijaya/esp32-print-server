#pragma once

#include <WebServer.h>

#include "bluetooth_manager.h"
#include "config_manager.h"
#include "print_server.h"
#include "wifi_manager.h"

namespace maxsi {

class WebConfigServer {
 public:
  WebConfigServer(ConfigManager& config, WifiManager& wifi,
                  BluetoothManager& bluetooth, PrintServer& print_server);
  void begin();
  void loop();

 private:
  void handleStatus();
  void handleWifiSave();
  void handlePrinterSave();
  void handleBluetoothScan();
  void handleBluetoothResults();
  bool ensureAuthenticated();
  void sendJsonMessage(int status, bool ok, const String& message);
  static String jsonEscape(const String& value);

  ConfigManager& config_;
  WifiManager& wifi_;
  BluetoothManager& bluetooth_;
  PrintServer& print_server_;
  WebServer server_;
  bool wifi_apply_pending_ = false;
  bool printer_apply_pending_ = false;
  uint32_t apply_after_ms_ = 0;
};

}  // namespace maxsi

