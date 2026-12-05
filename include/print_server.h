#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "bluetooth_manager.h"

namespace maxsi {

class PrintServer {
 public:
  explicit PrintServer(BluetoothManager& bluetooth);
  void begin();
  void loop();
  uint32_t jobCount() const;
  bool busy() const;
  bool lastJobOk() const;
  String lastResult();

 private:
  void acceptClient();
  void processCurrentJob();
  void closeClient(bool success, const char* reason);
  static void printTask(void* parameter);

  BluetoothManager& bluetooth_;
  WiFiServer server_;
  WiFiClient client_;
  uint32_t last_data_ms_ = 0;
  uint32_t job_count_ = 0;
  size_t job_bytes_ = 0;
  bool started_ = false;
  volatile bool job_active_ = false;
  volatile bool last_job_ok_ = true;
  TaskHandle_t print_task_handle_ = nullptr;
  SemaphoreHandle_t status_mutex_ = nullptr;
  char last_result_[96] = "Belum ada print job";
};

}  // namespace maxsi

