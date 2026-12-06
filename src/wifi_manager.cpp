#include "wifi_manager.h"

#include <WiFi.h>
#include <ESPmDNS.h>

#include "app_config.h"
#include "config_loader.h"
#include "constants.h"

namespace maxsi {

WifiManager::WifiManager(ConfigManager& config) : config_(config) {}

void WifiManager::begin() {
  const uint64_t chip_id = ESP.getEfuseMac();
  char suffix[7];
  snprintf(suffix, sizeof(suffix), "%06llX",
           static_cast<unsigned long long>(chip_id & 0xFFFFFF));
  ap_ssid_ = String(MAXSI_DEVICE_NAME) + "-Setup-" + suffix;
  ap_password_ = MAXSI_SETUP_AP_PASSWORD;

  WiFi.mode(config_.hasWifi() ? WIFI_AP_STA : WIFI_AP);
  WiFi.setHostname(MAXSI_DEVICE_NAME);
  // Retry dijadwalkan oleh koordinator agar WiFi dan Bluetooth tidak berebut
  // radio saat keduanya terputus.
  WiFi.setAutoReconnect(false);
  WiFi.persistent(false);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_11dBm);
  if (config_.hasWifi()) {
    connect();
  } else {
    startAccessPoint();
  }
}

void WifiManager::connect() {
  if (!config_.hasWifi()) {
    startAccessPoint();
    return;
  }
  last_attempt_ms_ = millis();
  WiFi.mode(WIFI_AP_STA);
  Serial.printf("[WiFi] Menghubungkan ke %s\n", config_.wifiSsid().c_str());
  WiFi.begin(config_.wifiSsid().c_str(), config_.wifiPassword().c_str());

  const uint32_t started_ms = millis();
  while (WiFi.status() != WL_CONNECTED &&
         millis() - started_ms < kWifiConnectTimeoutMs) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();

  if (connected()) {
    Serial.printf("[WiFi] Terhubung, IP: %s\n",
                  WiFi.localIP().toString().c_str());
    if (ap_active_) {
      ap_stop_at_ms_ = millis() + kSetupApGracePeriodMs;
      Serial.println("[WiFi] Setup AP tetap aktif 60 detik agar IP LAN dapat dilihat");
    }
  } else {
    stopMdns();
    Serial.println("[WiFi] Belum terhubung; akan mencoba kembali");
    startAccessPoint();
  }
}

void WifiManager::loop() {
  if (connected()) {
    startMdns();
    if (ap_active_ && ap_stop_at_ms_ != 0 &&
        static_cast<int32_t>(millis() - ap_stop_at_ms_) >= 0) {
      stopAccessPoint();
    }
  } else if (config_.hasWifi()) {
    stopMdns();
  } else if (!config_.hasWifi()) {
    startAccessPoint();
  }
}

void WifiManager::applyConfiguration() {
  WiFi.disconnect();
  last_attempt_ms_ = 0;
  scheduleConnect();
}

bool WifiManager::connected() const { return WiFi.status() == WL_CONNECTED; }

bool WifiManager::connecting() const { return connecting_; }

bool WifiManager::reconnectNeeded() const {
  return config_.hasWifi() && !connected();
}

bool WifiManager::reconnectDue(uint32_t now_ms) const {
  return reconnectNeeded() && !connecting_ &&
         now_ms - last_attempt_ms_ >= kWifiReconnectIntervalMs;
}

bool WifiManager::requestReconnect() { return scheduleConnect(); }

bool WifiManager::scheduleConnect() {
  if (connecting_ || !config_.hasWifi()) {
    return false;
  }
  last_attempt_ms_ = millis();
  connecting_ = true;
  const BaseType_t created =
      xTaskCreate(connectTask, "wifi-connect", 4096, this, 1, nullptr);
  if (created != pdPASS) {
    connecting_ = false;
    Serial.println("[WiFi] Gagal membuat background reconnect task");
    return false;
  }
  return true;
}

void WifiManager::connectTask(void* parameter) {
  auto* manager = static_cast<WifiManager*>(parameter);
  manager->connect();
  manager->connecting_ = false;
  vTaskDelete(nullptr);
}

bool WifiManager::accessPointActive() const { return ap_active_; }
String WifiManager::accessPointSsid() const { return ap_ssid_; }

void WifiManager::startAccessPoint() {
  if (ap_active_) {
    return;
  }
  const wifi_mode_t target_mode = config_.hasWifi() ? WIFI_AP_STA : WIFI_AP;
  if ((WiFi.getMode() & WIFI_AP) == 0) {
    WiFi.mode(target_mode);
  }
  const bool started =
      WiFi.softAP(ap_ssid_.c_str(), ap_password_.c_str(), 1, false, 4);
  if (!started) {
    Serial.println("[WiFi] ERROR: softAP gagal dimulai");
    return;
  }
  WiFi.setTxPower(WIFI_POWER_11dBm);
  ap_active_ = true;
  ap_stop_at_ms_ = 0;
  Serial.printf("[WiFi] Setup AP aktif: %s\n", ap_ssid_.c_str());
  Serial.printf("[WiFi] AP IP: %s, MAC: %s, channel: %d, TX power: %d\n",
                WiFi.softAPIP().toString().c_str(),
                WiFi.softAPmacAddress().c_str(),
                static_cast<int>(WiFi.channel()),
                static_cast<int>(WiFi.getTxPower()));
}

void WifiManager::stopAccessPoint() {
  if (!ap_active_) {
    return;
  }
  WiFi.softAPdisconnect(true);
  if (config_.hasWifi()) {
    WiFi.mode(WIFI_STA);
  }
  ap_active_ = false;
  ap_stop_at_ms_ = 0;
  Serial.println("[WiFi] Setup AP dinonaktifkan; dashboard tetap aktif di LAN");
}

void WifiManager::startMdns() {
  if (mdns_active_ || !connected()) {
    return;
  }
  if (!MDNS.begin("maxsi-print")) {
    Serial.println("[mDNS] Gagal memulai maxsi-print.local");
    return;
  }
  MDNS.addService("http", "tcp", 80);
  MDNS.addService("printer", "tcp", 9100);
  mdns_active_ = true;
  Serial.println("[mDNS] Dashboard: http://maxsi-print.local");
}

void WifiManager::stopMdns() {
  if (!mdns_active_) {
    return;
  }
  MDNS.end();
  mdns_active_ = false;
}

}  // namespace maxsi

