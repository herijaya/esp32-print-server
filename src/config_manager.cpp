#include "config_manager.h"

namespace maxsi {

bool ConfigManager::begin() {
  if (!preferences_.begin("maxsi-print", false)) {
    Serial.println("[Config] Gagal membuka NVS");
    return false;
  }
  wifi_ssid_ = preferences_.getString("wifi_ssid", "");
  wifi_password_ = preferences_.getString("wifi_pass", "");
  printer_name_ = preferences_.getString("bt_name", "");
  printer_mac_ = preferences_.getString("bt_mac", "");
  printer_pin_ = preferences_.getString("bt_pin", "");
  Serial.printf("[Config] WiFi: %s, printer: %s\n",
                hasWifi() ? "tersimpan" : "belum diatur",
                hasPrinter() ? "tersimpan" : "belum dipilih");
  return true;
}

const String& ConfigManager::wifiSsid() const { return wifi_ssid_; }
const String& ConfigManager::wifiPassword() const { return wifi_password_; }
const String& ConfigManager::printerName() const { return printer_name_; }
const String& ConfigManager::printerMac() const { return printer_mac_; }
const String& ConfigManager::printerPin() const { return printer_pin_; }

bool ConfigManager::hasWifi() const { return !wifi_ssid_.isEmpty(); }
bool ConfigManager::hasPrinter() const {
  return !printer_mac_.isEmpty() || !printer_name_.isEmpty();
}

bool ConfigManager::saveWifi(const String& ssid, const String& password) {
  if (ssid.isEmpty() || ssid.length() > 32 || password.length() > 64) {
    return false;
  }
  if (preferences_.putString("wifi_ssid", ssid) == 0) {
    return false;
  }
  if (preferences_.putString("wifi_pass", password) == 0 && !password.isEmpty()) {
    return false;
  }
  wifi_ssid_ = ssid;
  wifi_password_ = password;
  return true;
}

bool ConfigManager::savePrinter(const String& name, const String& mac,
                                const String& pin) {
  if ((name.isEmpty() && mac.isEmpty()) || name.length() > 64 ||
      mac.length() > 17 || pin.length() > 16) {
    return false;
  }
  preferences_.putString("bt_name", name);
  preferences_.putString("bt_mac", mac);
  preferences_.putString("bt_pin", pin);
  printer_name_ = name;
  printer_mac_ = mac;
  printer_pin_ = pin;
  return true;
}

}  // namespace maxsi

