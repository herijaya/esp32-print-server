#include "bluetooth_manager.h"

#include "BTAddress.h"
#include "app_config.h"
#include "constants.h"

namespace maxsi {

BluetoothManager::BluetoothManager(ConfigManager& config)
    : config_(config), scan_mutex_(xSemaphoreCreateMutex()) {}

bool BluetoothManager::begin() {
  initialized_ = static_cast<bool>(bluetooth_.begin(MAXSI_DEVICE_NAME, true));
  if (!initialized_) {
    Serial.println("[BT] Gagal memulai Bluetooth Classic dalam mode master");
    return false;
  }

  Serial.println("[BT] Bluetooth Classic SPP siap");
  if (config_.hasPrinter()) {
    scheduleConnect();
  }
  return true;
}

void BluetoothManager::loop() {
  if (scanning_ && millis() - scan_started_ms_ > 12000) {
    bluetooth_.discoverStop();
    scanning_ = false;
    Serial.println("[BT] Scan selesai");
  }
  if (!initialized_ || connected() || connecting_) {
    return;
  }
  if (!scanning_ && config_.hasPrinter() &&
      millis() - last_attempt_ms_ >= kBluetoothRetryIntervalMs) {
    scheduleConnect();
  }
}

bool BluetoothManager::connected() { return initialized_ && bluetooth_.connected(); }

size_t BluetoothManager::write(const uint8_t* data, size_t length) {
  if (!connected()) {
    return 0;
  }
  return bluetooth_.write(data, length);
}

void BluetoothManager::applyConfiguration() {
  if (!initialized_) {
    return;
  }
  if (connected()) {
    bluetooth_.disconnect();
  }
  last_attempt_ms_ = 0;
  scheduleConnect();
}

bool BluetoothManager::startScan() {
  if (!initialized_ || scanning_ || connecting_) {
    return false;
  }
  if (connected()) {
    bluetooth_.disconnect();
  }
  if (xSemaphoreTake(scan_mutex_, pdMS_TO_TICKS(100)) == pdTRUE) {
    scan_results_.clear();
    xSemaphoreGive(scan_mutex_);
  }
  scanning_ = true;
  scan_started_ms_ = millis();
  const bool started = static_cast<bool>(bluetooth_.discoverAsync(
      [this](const BluetoothSerial::DiscoveryResult& result) {
        addScanResult(result);
      },
      10000));
  if (!started) {
    scanning_ = false;
  }
  Serial.println(started ? "[BT] Scan dimulai" : "[BT] Scan gagal dimulai");
  return started;
}

bool BluetoothManager::scanning() const { return scanning_; }

bool BluetoothManager::connecting() const { return connecting_; }

std::vector<BluetoothManager::DeviceInfo> BluetoothManager::scanResults() const {
  std::vector<DeviceInfo> copy;
  if (xSemaphoreTake(scan_mutex_, pdMS_TO_TICKS(100)) == pdTRUE) {
    copy = scan_results_;
    xSemaphoreGive(scan_mutex_);
  }
  return copy;
}

bool BluetoothManager::connectPrinter() {
  last_attempt_ms_ = millis();
  bool result = false;

  if (!config_.printerPin().isEmpty()) {
    bluetooth_.setPin(config_.printerPin().c_str());
  }
  if (!config_.printerMac().isEmpty()) {
    BTAddress address(config_.printerMac());
    Serial.printf("[BT] Menghubungkan ke MAC %s\n",
                  config_.printerMac().c_str());
    result = static_cast<bool>(bluetooth_.connect(address));
  } else if (!config_.printerName().isEmpty()) {
    Serial.printf("[BT] Menghubungkan ke %s\n",
                  config_.printerName().c_str());
    result = static_cast<bool>(bluetooth_.connect(config_.printerName()));
  } else {
    Serial.println("[BT] Nama atau MAC printer belum dikonfigurasi");
    return false;
  }

  Serial.println(result ? "[BT] Printer terhubung" : "[BT] Printer belum terhubung");
  return result;
}

bool BluetoothManager::scheduleConnect() {
  if (!initialized_ || connecting_ || scanning_ || !config_.hasPrinter()) {
    return false;
  }
  connecting_ = true;
  const BaseType_t created =
      xTaskCreate(connectTask, "bt-connect", 4096, this, 1, nullptr);
  if (created != pdPASS) {
    connecting_ = false;
    last_attempt_ms_ = millis();
    Serial.println("[BT] Gagal membuat background reconnect task");
    return false;
  }
  return true;
}

void BluetoothManager::connectTask(void* parameter) {
  auto* manager = static_cast<BluetoothManager*>(parameter);
  manager->connectPrinter();
  manager->last_attempt_ms_ = millis();
  manager->connecting_ = false;
  vTaskDelete(nullptr);
}

void BluetoothManager::addScanResult(
    const BluetoothSerial::DiscoveryResult& result) {
  const String mac = result.address.toString();
  if (xSemaphoreTake(scan_mutex_, pdMS_TO_TICKS(100)) != pdTRUE) {
    return;
  }
  for (auto& existing : scan_results_) {
    if (existing.mac == mac) {
      existing.rssi = result.rssi;
      if (!result.name.isEmpty()) {
        existing.name = result.name;
      }
      xSemaphoreGive(scan_mutex_);
      return;
    }
  }
  if (scan_results_.size() < 20) {
    scan_results_.push_back({result.name, mac, result.rssi});
  }
  xSemaphoreGive(scan_mutex_);
}

}  // namespace maxsi

