#pragma once

#include <Arduino.h>
#include <Preferences.h>

namespace maxsi {

class ConfigManager {
 public:
  bool begin();

  const String& wifiSsid() const;
  const String& wifiPassword() const;
  const String& printerName() const;
  const String& printerMac() const;
  const String& printerPin() const;

  bool hasWifi() const;
  bool hasPrinter() const;
  bool saveWifi(const String& ssid, const String& password);
  bool savePrinter(const String& name, const String& mac, const String& pin);

 private:
  Preferences preferences_;
  String wifi_ssid_;
  String wifi_password_;
  String printer_name_;
  String printer_mac_;
  String printer_pin_;
};

}  // namespace maxsi

