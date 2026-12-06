#include "bluetooth_manager.h"

#include <cstring>

#include "BTAddress.h"
#include "esp32-hal-alloc-bt-classic-mem.h"
#include "esp32-hal-bt.h"
#include "esp_bt_device.h"
#include "app_config.h"
#include "constants.h"

namespace maxsi {
namespace {
constexpr size_t kSppChunkSize = 256;
constexpr uint32_t kWriteTimeoutMs = 15000;
constexpr uint32_t kConnectTimeoutMs = 15000;

String addressToString(const uint8_t* address) {
  char text[18];
  snprintf(text, sizeof(text), "%02x:%02x:%02x:%02x:%02x:%02x",
           address[0], address[1], address[2], address[3], address[4], address[5]);
  return String(text);
}
}  // namespace

BluetoothManager* BluetoothManager::instance_ = nullptr;

BluetoothManager::BluetoothManager(ConfigManager& config)
    : config_(config), events_(xEventGroupCreate()),
      scan_mutex_(xSemaphoreCreateMutex()), write_mutex_(xSemaphoreCreateMutex()) {}

bool BluetoothManager::begin() {
  if (!events_ || !scan_mutex_ || !write_mutex_) {
    Serial.println("[BT] Gagal mengalokasikan sinkronisasi SPP");
    return false;
  }
  instance_ = this;
  if (!btBluedroidHostAcquire()) {
    Serial.println("[BT] Gagal memulai Bluedroid host");
    return false;
  }
  if (esp_bt_gap_register_callback(gapCallback) != ESP_OK ||
      esp_spp_register_callback(sppCallback) != ESP_OK) {
    Serial.println("[BT] Gagal memasang callback GAP/SPP");
    return false;
  }
  esp_spp_cfg_t spp_config = BT_SPP_DEFAULT_CONFIG();
  spp_config.mode = ESP_SPP_MODE_CB;
  if (esp_spp_enhanced_init(&spp_config) != ESP_OK) {
    Serial.println("[BT] Gagal menginisialisasi native SPP");
    return false;
  }
  const EventBits_t ready = xEventGroupWaitBits(
      events_, kSppReadyBit, pdFALSE, pdTRUE, pdMS_TO_TICKS(5000));
  if (!(ready & kSppReadyBit)) {
    Serial.println("[BT] Native SPP tidak siap dalam 5 detik");
    return false;
  }
  esp_bt_gap_set_device_name(MAXSI_DEVICE_NAME);
  esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
  initialized_ = true;
  Serial.println("[BT] Native SPP initiator siap dan tidak terlihat");
  if (config_.hasPrinter()) scheduleConnect();
  return true;
}

void BluetoothManager::loop() {
  if (!initialized_ || connected_ || scanning_) return;
  if (connecting_) {
    if (millis() - connect_started_ms_ >= kConnectTimeoutMs)
      connectionFailed("timeout koneksi");
    return;
  }
}

bool BluetoothManager::connected() const { return connected_; }

size_t BluetoothManager::write(const uint8_t* data, size_t length) {
  if (!data || !length || !connected_ || !spp_handle_) return 0;
  if (xSemaphoreTake(write_mutex_, pdMS_TO_TICKS(kWriteTimeoutMs)) != pdTRUE) {
    disconnectForRecovery("mutex write Bluetooth timeout");
    return 0;
  }
  size_t total = 0;
  while (total < length && connected_) {
    const size_t chunk = min(kSppChunkSize, length - total);
    const uint32_t chunk_started_ms = millis();
    bool queued = false;
    while (!queued && connected_ &&
           millis() - chunk_started_ms < kWriteTimeoutMs) {
      const EventBits_t ready = xEventGroupWaitBits(
          events_, kWritableBit | kDisconnectedBit, pdFALSE, pdFALSE,
          pdMS_TO_TICKS(kWriteTimeoutMs));
      if (!(ready & kWritableBit) || (ready & kDisconnectedBit)) break;

      xEventGroupClearBits(events_, kWriteDoneBit);
      const esp_err_t result = esp_spp_write(
          spp_handle_, static_cast<int>(chunk),
          const_cast<uint8_t*>(data + total));
      if (result == ESP_OK) {
        queued = true;
      } else if (result == ESP_ERR_NO_MEM) {
        xEventGroupClearBits(events_, kWritableBit);
      } else {
        Serial.printf("[BT] esp_spp_write gagal: %d\n",
                      static_cast<int>(result));
        break;
      }
    }
    if (!queued) break;
    const EventBits_t bits = xEventGroupWaitBits(
        events_, kWriteDoneBit | kDisconnectedBit, pdTRUE, pdFALSE,
        pdMS_TO_TICKS(kWriteTimeoutMs));
    if (!(bits & kWriteDoneBit) || (bits & kDisconnectedBit)) break;
    total += chunk;
  }
  xSemaphoreGive(write_mutex_);
  if (total != length) {
    disconnectForRecovery("congestion/write Bluetooth tidak pulih");
  }
  return total;
}

void BluetoothManager::flush() {
  if (write_mutex_ && xSemaphoreTake(write_mutex_, pdMS_TO_TICKS(kWriteTimeoutMs)) == pdTRUE)
    xSemaphoreGive(write_mutex_);
}

void BluetoothManager::applyConfiguration() {
  if (!initialized_) return;
  if (connected_ && spp_handle_) esp_spp_disconnect(spp_handle_);
  connected_ = false;
  connecting_ = false;
  last_attempt_ms_ = millis();
  scheduleConnect();
}

bool BluetoothManager::startScan() {
  if (!initialized_ || scanning_ || connecting_) return false;
  if (connected_ && spp_handle_) esp_spp_disconnect(spp_handle_);
  if (xSemaphoreTake(scan_mutex_, pdMS_TO_TICKS(100)) == pdTRUE) {
    scan_results_.clear();
    xSemaphoreGive(scan_mutex_);
  }
  scanning_ = esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 8, 0) == ESP_OK;
  Serial.println(scanning_ ? "[BT] Scan native dimulai" : "[BT] Scan native gagal");
  return scanning_;
}

bool BluetoothManager::scanning() const { return scanning_; }
bool BluetoothManager::connecting() const { return connecting_; }

bool BluetoothManager::reconnectNeeded() const {
  return initialized_ && config_.hasPrinter() && !connected_ && !scanning_;
}

bool BluetoothManager::reconnectDue(uint32_t now_ms) const {
  return reconnectNeeded() && !connecting_ &&
         now_ms - last_attempt_ms_ >= kBluetoothReconnectIntervalMs;
}

bool BluetoothManager::requestReconnect() { return scheduleConnect(); }

std::vector<BluetoothManager::DeviceInfo> BluetoothManager::scanResults() const {
  std::vector<DeviceInfo> copy;
  if (xSemaphoreTake(scan_mutex_, pdMS_TO_TICKS(100)) == pdTRUE) {
    copy = scan_results_;
    xSemaphoreGive(scan_mutex_);
  }
  return copy;
}

bool BluetoothManager::scheduleConnect() {
  if (!initialized_ || connecting_ || scanning_ || connected_ || !config_.hasPrinter()) return false;
  last_attempt_ms_ = millis();
  if (config_.printerMac().isEmpty()) {
    connectionFailed("MAC printer kosong; scan dan pilih printer");
    return false;
  }
  BTAddress address(config_.printerMac());
  if (!address) {
    connectionFailed("MAC printer tidak valid");
    return false;
  }
  address.toEspBdAddr(target_address_);
  configureLegacyPin();
  connecting_ = true;
  connect_started_ms_ = millis();
  Serial.printf("[BT] SDP discovery ke %s\n", config_.printerMac().c_str());
  if (esp_spp_start_discovery(target_address_) != ESP_OK) {
    connectionFailed("gagal memulai SDP discovery");
    return false;
  }
  return true;
}

void BluetoothManager::connectionFailed(const char* reason) {
  connecting_ = false;
  connected_ = false;
  spp_handle_ = 0;
  Serial.printf("[BT] %s; retry tetap %lu detik dari percobaan terakhir\n",
                reason,
                static_cast<unsigned long>(kBluetoothReconnectIntervalMs / 1000));
}

void BluetoothManager::disconnectForRecovery(const char* reason) {
  const uint32_t handle = spp_handle_;
  connected_ = false;
  connecting_ = false;
  spp_handle_ = 0;
  last_attempt_ms_ = millis();
  xEventGroupClearBits(events_, kWritableBit);
  xEventGroupSetBits(events_, kDisconnectedBit);
  Serial.printf("[BT] %s; sesi SPP diputus untuk recovery\n", reason);

  if (handle != 0) {
    const esp_err_t result = esp_spp_disconnect(handle);
    if (result != ESP_OK) {
      Serial.printf("[BT] esp_spp_disconnect gagal: %d\n",
                    static_cast<int>(result));
    }
  }
}

void BluetoothManager::gapCallback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t* param) {
  if (instance_) instance_->handleGapEvent(event, param);
}
void BluetoothManager::sppCallback(esp_spp_cb_event_t event, esp_spp_cb_param_t* param) {
  if (instance_) instance_->handleSppEvent(event, param);
}

void BluetoothManager::handleGapEvent(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t* param) {
  switch (event) {
    case ESP_BT_GAP_DISC_RES_EVT:
      if (scanning_) addScanResult(param->disc_res);
      break;
    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
      if (param->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED && scanning_) {
        scanning_ = false;
        Serial.println("[BT] Scan native selesai");
      }
      break;
    case ESP_BT_GAP_PIN_REQ_EVT: {
      esp_bt_pin_code_t code = {};
      const size_t length = strnlen(pin_, sizeof(pin_) - 1);
      if (length && !param->pin_req.min_16_digit) {
        memcpy(code, pin_, length);
        esp_bt_gap_pin_reply(param->pin_req.bda, true, static_cast<uint8_t>(length), code);
      } else {
        esp_bt_gap_pin_reply(param->pin_req.bda, false, 0, code);
      }
      break;
    }
    case ESP_BT_GAP_AUTH_CMPL_EVT:
      if (param->auth_cmpl.stat != ESP_BT_STATUS_SUCCESS)
        connectionFailed("autentikasi printer gagal");
      break;
    case ESP_BT_GAP_CFM_REQ_EVT:
      esp_bt_gap_ssp_confirm_reply(param->cfm_req.bda, true);
      break;
    default: break;
  }
}

void BluetoothManager::handleSppEvent(esp_spp_cb_event_t event, esp_spp_cb_param_t* param) {
  switch (event) {
    case ESP_SPP_INIT_EVT:
      if (param->init.status == ESP_SPP_SUCCESS) xEventGroupSetBits(events_, kSppReadyBit);
      break;
    case ESP_SPP_DISCOVERY_COMP_EVT:
      if (!connecting_) break;
      if (param->disc_comp.status == ESP_SPP_SUCCESS && param->disc_comp.scn_num) {
        if (esp_spp_connect(ESP_SPP_SEC_AUTHENTICATE, ESP_SPP_ROLE_MASTER,
                            param->disc_comp.scn[0], target_address_) != ESP_OK)
          connectionFailed("gagal memulai koneksi SPP");
      } else connectionFailed("service SPP printer tidak ditemukan");
      break;
    case ESP_SPP_OPEN_EVT:
      if (param->open.status == ESP_SPP_SUCCESS) {
        spp_handle_ = param->open.handle;
        connected_ = true;
        connecting_ = false;
        xEventGroupClearBits(events_, kDisconnectedBit);
        xEventGroupSetBits(events_, kWritableBit);
        Serial.println("[BT] Printer terhubung via native SPP");
      } else connectionFailed("SPP open gagal");
      break;
    case ESP_SPP_CLOSE_EVT:
      connected_ = false;
      connecting_ = false;
      spp_handle_ = 0;
      xEventGroupClearBits(events_, kWritableBit);
      xEventGroupSetBits(events_, kDisconnectedBit);
      last_attempt_ms_ = millis();
      connectionFailed("printer memutus koneksi");
      break;
    case ESP_SPP_WRITE_EVT:
      if (param->write.status == ESP_SPP_SUCCESS) {
        if (param->write.cong) {
          xEventGroupClearBits(events_, kWritableBit);
        } else {
          xEventGroupSetBits(events_, kWritableBit);
        }
        xEventGroupSetBits(events_, kWriteDoneBit);
      } else {
        xEventGroupSetBits(events_, kDisconnectedBit);
      }
      break;
    case ESP_SPP_CONG_EVT:
      if (param->cong.cong) {
        xEventGroupClearBits(events_, kWritableBit);
      } else {
        xEventGroupSetBits(events_, kWritableBit);
      }
      break;
    default: break;
  }
}

void BluetoothManager::addScanResult(const esp_bt_gap_cb_param_t::disc_res_param& result) {
  String name;
  int8_t rssi = -128;
  for (int i = 0; i < result.num_prop; ++i) {
    const esp_bt_gap_dev_prop_t& property = result.prop[i];
    if (property.type == ESP_BT_GAP_DEV_PROP_BDNAME && property.val) {
      char text[ESP_BT_GAP_MAX_BDNAME_LEN + 1] = {};
      const size_t length = min(static_cast<size_t>(property.len), sizeof(text) - 1);
      memcpy(text, property.val, length);
      name = String(text);
    } else if (property.type == ESP_BT_GAP_DEV_PROP_RSSI && property.val) {
      rssi = *static_cast<const int8_t*>(property.val);
    } else if (property.type == ESP_BT_GAP_DEV_PROP_EIR && property.val && name.isEmpty()) {
      uint8_t length = 0;
      uint8_t* found = esp_bt_gap_resolve_eir_data(static_cast<uint8_t*>(property.val),
          ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &length);
      if (!found) found = esp_bt_gap_resolve_eir_data(static_cast<uint8_t*>(property.val),
          ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &length);
      if (found && length) {
        char text[ESP_BT_GAP_MAX_BDNAME_LEN + 1] = {};
        memcpy(text, found, min(static_cast<size_t>(length), sizeof(text) - 1));
        name = String(text);
      }
    }
  }
  const String mac = addressToString(result.bda);
  if (xSemaphoreTake(scan_mutex_, pdMS_TO_TICKS(100)) != pdTRUE) return;
  for (auto& existing : scan_results_) {
    if (existing.mac == mac) {
      existing.rssi = rssi;
      if (!name.isEmpty()) existing.name = name;
      xSemaphoreGive(scan_mutex_);
      return;
    }
  }
  if (scan_results_.size() < 20) scan_results_.push_back({name, mac, rssi});
  xSemaphoreGive(scan_mutex_);
}

void BluetoothManager::configureLegacyPin() {
  memset(pin_, 0, sizeof(pin_));
  const String& configured = config_.printerPin();
  const size_t length = min(static_cast<size_t>(configured.length()), sizeof(pin_) - 1);
  memcpy(pin_, configured.c_str(), length);
  if (length) {
    esp_bt_pin_code_t code = {};
    memcpy(code, pin_, length);
    esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_FIXED, static_cast<uint8_t>(length), code);
  }
}

}  // namespace maxsi
