#include "board/sd_bus.h"
#include <Arduino.h>

namespace {
SemaphoreHandle_t s_lock = nullptr;
}

void sdbus_init() {
  if (!s_lock) s_lock = xSemaphoreCreateMutex();
}

void sdbus_take() {
  if (s_lock) xSemaphoreTake(s_lock, portMAX_DELAY);
}

bool sdbus_try_take() {
  return !s_lock || xSemaphoreTake(s_lock, 0) == pdTRUE;
}

void sdbus_give() {
  if (s_lock) xSemaphoreGive(s_lock);
}
