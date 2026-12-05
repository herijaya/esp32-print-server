#include <Arduino.h>

#include "bluetooth_manager.h"
#include "config_manager.h"
#include "constants.h"
#include "print_server.h"
#include "web_server.h"
#include "wifi_manager.h"

namespace {

maxsi::ConfigManager config_manager;
maxsi::WifiManager wifi_manager(config_manager);
maxsi::BluetoothManager bluetooth_manager(config_manager);
maxsi::PrintServer print_server(bluetooth_manager);
maxsi::WebConfigServer web_server(config_manager, wifi_manager,
                                  bluetooth_manager, print_server);

}  // namespace

void setup() {
  Serial.begin(maxsi::kSerialBaud);
  delay(500);
  Serial.println();
  Serial.println("MAXsi Print Server - Phase 1");

  config_manager.begin();
  wifi_manager.begin();
  bluetooth_manager.begin();
  print_server.begin();
  web_server.begin();
}

void loop() {
  wifi_manager.loop();
  bluetooth_manager.loop();
  print_server.loop();
  web_server.loop();
  delay(1);
}

