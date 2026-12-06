#include "print_server.h"

#include "app_config.h"
#include "constants.h"

namespace maxsi {

PrintServer::PrintServer(BluetoothManager& bluetooth)
    : bluetooth_(bluetooth),
      server_(MAXSI_TCP_PORT),
      status_mutex_(xSemaphoreCreateMutex()),
      queue_mutex_(xSemaphoreCreateMutex()) {}

void PrintServer::begin() {
  if (!status_mutex_ || !queue_mutex_) {
    Serial.println("[TCP] Gagal membuat mutex print server");
    return;
  }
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

bool PrintServer::busy() const {
  bool result = true;
  if (xSemaphoreTake(queue_mutex_, portMAX_DELAY) == pdTRUE) {
    result = job_active_ || queue_count_ > 0;
    xSemaphoreGive(queue_mutex_);
  }
  return result;
}

size_t PrintServer::queueDepth() const {
  size_t result = 0;
  if (xSemaphoreTake(queue_mutex_, portMAX_DELAY) == pdTRUE) {
    result = queue_count_;
    xSemaphoreGive(queue_mutex_);
  }
  return result;
}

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

  if (!bluetooth_.connected()) {
    Serial.println("[TCP] Job baru ditolak: printer Bluetooth terputus");
    pending.stop();
    return;
  }

  if (print_task_handle_ == nullptr) {
    pending.stop();
    return;
  }

  uint32_t job_id = 0;
  size_t position = 0;
  if (xSemaphoreTake(queue_mutex_, pdMS_TO_TICKS(50)) != pdTRUE) {
    Serial.println("[TCP] Job baru ditolak: mutex antrean sibuk");
    pending.stop();
    return;
  }
  if (queue_count_ >= kPendingPrintJobCapacity) {
    xSemaphoreGive(queue_mutex_);
    Serial.println("[TCP] Job baru ditolak: antrean penuh");
    pending.stop();
    return;
  }
  job_id = ++job_count_;
  pending.setNoDelay(true);
  queued_clients_[queue_tail_] = pending;
  queued_job_ids_[queue_tail_] = job_id;
  queue_tail_ = (queue_tail_ + 1) % kPendingPrintJobCapacity;
  ++queue_count_;
  position = queue_count_;
  xSemaphoreGive(queue_mutex_);

  Serial.printf("[TCP] Job #%lu masuk antrean posisi %u dari %s\n",
                static_cast<unsigned long>(job_id),
                static_cast<unsigned int>(position),
                pending.remoteIP().toString().c_str());
  xTaskNotifyGive(print_task_handle_);
}

bool PrintServer::startNextJob() {
  if (xSemaphoreTake(queue_mutex_, portMAX_DELAY) != pdTRUE) return false;
  if (job_active_ || queue_count_ == 0) {
    xSemaphoreGive(queue_mutex_);
    return false;
  }

  client_ = queued_clients_[queue_head_];
  active_job_id_ = queued_job_ids_[queue_head_];
  queued_clients_[queue_head_] = WiFiClient();
  queued_job_ids_[queue_head_] = 0;
  queue_head_ = (queue_head_ + 1) % kPendingPrintJobCapacity;
  --queue_count_;
  job_active_ = true;
  xSemaphoreGive(queue_mutex_);

  last_data_ms_ = millis();
  job_bytes_ = 0;
  Serial.printf("[TCP] Job #%lu mulai diproses; %u job menunggu\n",
                static_cast<unsigned long>(active_job_id_),
                static_cast<unsigned int>(queue_count_));
  return true;
}

void PrintServer::processCurrentJob() {
  uint8_t buffer[kPrintBufferSize];
  while (job_active_) {
    if (!client_.connected() && client_.available() == 0) {
      if (job_bytes_ > 0) {
        bluetooth_.flush();
        closeClient(true, "selesai");
      } else {
        closeClient(false, "client menutup koneksi tanpa data");
      }
      break;
    }
    if (!bluetooth_.connected()) {
      closeClient(false, "printer Bluetooth terputus", true);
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
          closeClient(false, "pengiriman Bluetooth gagal/terputus", true);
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

void PrintServer::closeClient(bool success, const char* reason,
                              bool reset_queue) {
  if (!job_active_) {
    return;
  }
  client_.stop();
  size_t discarded = 0;
  if (reset_queue) {
    discarded = resetQueuedJobs();
  } else if (xSemaphoreTake(queue_mutex_, portMAX_DELAY) == pdTRUE) {
    job_active_ = false;
    xSemaphoreGive(queue_mutex_);
  }
  last_job_ok_ = success;
  if (xSemaphoreTake(status_mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
    snprintf(last_result_, sizeof(last_result_),
             "Job #%lu: %s (%u byte, %u antrean direset)",
             static_cast<unsigned long>(active_job_id_), reason,
             static_cast<unsigned int>(job_bytes_),
             static_cast<unsigned int>(discarded));
    xSemaphoreGive(status_mutex_);
  }
  Serial.printf("[TCP] Job #%lu %s (%s), %u byte diteruskan, %u antrean direset\n",
                static_cast<unsigned long>(active_job_id_), reason,
                success ? "berhasil" : "gagal",
                static_cast<unsigned int>(job_bytes_),
                static_cast<unsigned int>(discarded));
  job_bytes_ = 0;
  active_job_id_ = 0;
}

size_t PrintServer::resetQueuedJobs() {
  size_t discarded = 0;
  if (xSemaphoreTake(queue_mutex_, portMAX_DELAY) != pdTRUE) return 0;
  discarded = queue_count_;
  while (queue_count_ > 0) {
    queued_clients_[queue_head_].stop();
    queued_clients_[queue_head_] = WiFiClient();
    queued_job_ids_[queue_head_] = 0;
    queue_head_ = (queue_head_ + 1) % kPendingPrintJobCapacity;
    --queue_count_;
  }
  queue_head_ = 0;
  queue_tail_ = 0;
  job_active_ = false;
  xSemaphoreGive(queue_mutex_);
  return discarded;
}

void PrintServer::printTask(void* parameter) {
  auto* server = static_cast<PrintServer*>(parameter);
  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    while (server->startNextJob()) {
      server->processCurrentJob();
    }
  }
}

}  // namespace maxsi

