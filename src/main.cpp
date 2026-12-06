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

enum class ReconnectTarget { kWifi, kBluetooth };

ReconnectTarget next_reconnect_target = ReconnectTarget::kWifi;
uint32_t last_coordinated_attempt_ms = 0;

void coordinateReconnects() {
  const uint32_t now = millis();
  const bool wifi_needed = wifi_manager.reconnectNeeded();
  const bool bluetooth_needed = bluetooth_manager.reconnectNeeded();

  if (!wifi_needed && !bluetooth_needed) return;

  if (wifi_needed && bluetooth_needed) {
    if (now - last_coordinated_attempt_ms < maxsi::kReconnectIntervalMs) return;

    if (next_reconnect_target == ReconnectTarget::kWifi) {
      if (!wifi_manager.reconnectDue(now)) return;
      if (wifi_manager.requestReconnect()) {
        last_coordinated_attempt_ms = now;
        next_reconnect_target = ReconnectTarget::kBluetooth;
        Serial.println("[Reconnect] WiFi dicoba; giliran berikutnya Bluetooth");
      }
    } else {
      if (!bluetooth_manager.reconnectDue(now)) return;
      if (bluetooth_manager.requestReconnect()) {
        last_coordinated_attempt_ms = now;
        next_reconnect_target = ReconnectTarget::kWifi;
        Serial.println("[Reconnect] Bluetooth dicoba; giliran berikutnya WiFi");
      }
    }
    return;
  }

  if (wifi_needed && wifi_manager.reconnectDue(now) &&
      wifi_manager.requestReconnect()) {
    last_coordinated_attempt_ms = now;
    next_reconnect_target = ReconnectTarget::kBluetooth;
    Serial.println("[Reconnect] WiFi dicoba ulang");
  } else if (bluetooth_needed && bluetooth_manager.reconnectDue(now) &&
             bluetooth_manager.requestReconnect()) {
    last_coordinated_attempt_ms = now;
    next_reconnect_target = ReconnectTarget::kWifi;
    Serial.println("[Reconnect] Bluetooth dicoba ulang");
  }
}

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
  coordinateReconnects();
  print_server.loop();
  web_server.loop();
  delay(1);
}

