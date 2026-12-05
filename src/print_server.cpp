#include "print_server.h"

#include "app_config.h"
#include "constants.h"

namespace maxsi {

PrintServer::PrintServer(BluetoothManager& bluetooth)
    : bluetooth_(bluetooth),
      server_(MAXSI_TCP_PORT),
      status_mutex_(xSemaphoreCreateMutex()) {}

void PrintServer::begin() {
  if (xTaskCreate(printTask, "print-worker", 4096, this, 1,
                  &print_task_handle_) != pdPASS) {
    Serial.println("[TCP] Gagal membuat print worker");
    return;
  }
  server_.begin();
  server_.setNoDelay(true);
  started_ = true;
  Serial.printf("[TCP] RAW print server aktif di port %u\n", MAXSI_TCP_PORT);
}

void PrintServer::loop() {
  if (!started_) {
    return;
  }
  acceptClient();
}

uint32_t PrintServer::jobCount() const { return job_count_; }

bool PrintServer::busy() const { return job_active_; }

bool PrintServer::lastJobOk() const { return last_job_ok_; }

String PrintServer::lastResult() {
  String result;
  if (xSemaphoreTake(status_mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
    result = last_result_;
    xSemaphoreGive(status_mutex_);
  }
  return result;
}

void PrintServer::acceptClient() {
  WiFiClient pending = server_.accept();
  if (!pending) {
    return;
  }

  if (job_active_) {
    Serial.println("[TCP] Job baru ditolak: printer sedang sibuk");
    pending.stop();
    return;
  }

  client_ = pending;
  client_.setNoDelay(true);
  last_data_ms_ = millis();
  job_bytes_ = 0;
  ++job_count_;
  job_active_ = true;
  Serial.printf("[TCP] Job #%lu diterima dari %s\n",
                static_cast<unsigned long>(job_count_),
                client_.remoteIP().toString().c_str());
  if (print_task_handle_ == nullptr) {
    closeClient(false, "gagal membuat print task");
    return;
  }
  xTaskNotifyGive(print_task_handle_);
}

void PrintServer::processCurrentJob() {
  uint8_t buffer[kPrintBufferSize];
  while (job_active_) {
    if (!client_.connected() && client_.available() == 0) {
      if (job_bytes_ > 0) {
        bluetooth_.flush();
      }
      closeClient(true, "selesai");
      break;
    }
    if (!bluetooth_.connected()) {
      closeClient(false, "printer Bluetooth terputus");
      break;
    }

    const int available = client_.available();
    if (available > 0) {
      const size_t requested =
          min(static_cast<size_t>(available), sizeof(buffer));
      const int received = client_.read(buffer, requested);
      if (received > 0) {
        last_data_ms_ = millis();
        const size_t written =
            bluetooth_.write(buffer, static_cast<size_t>(received));
        job_bytes_ += written;
        if (written != static_cast<size_t>(received)) {
          closeClient(false, "antrean Bluetooth penuh/terputus");
          break;
        }
      }
    } else if (millis() - last_data_ms_ >= kClientIdleTimeoutMs) {
      if (job_bytes_ > 0) {
        bluetooth_.flush();
        closeClient(true, "selesai setelah idle");
      } else {
        closeClient(false, "TCP idle timeout tanpa data");
      }
      break;
    }
    vTaskDelay(pdMS_TO_TICKS(1));
  }
}

void PrintServer::closeClient(bool success, const char* reason) {
  if (!job_active_) {
    return;
  }
  client_.stop();
  last_job_ok_ = success;
  if (xSemaphoreTake(status_mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
    snprintf(last_result_, sizeof(last_result_), "Job #%lu: %s (%u byte)",
             static_cast<unsigned long>(job_count_), reason,
             static_cast<unsigned int>(job_bytes_));
    xSemaphoreGive(status_mutex_);
  }
  Serial.printf("[TCP] Job #%lu %s (%s), %u byte diteruskan\n",
                static_cast<unsigned long>(job_count_), reason,
                success ? "berhasil" : "gagal",
                static_cast<unsigned int>(job_bytes_));
  job_bytes_ = 0;
  job_active_ = false;
}

void PrintServer::printTask(void* parameter) {
  auto* server = static_cast<PrintServer*>(parameter);
  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    server->processCurrentJob();
  }
}

}  // namespace maxsi

