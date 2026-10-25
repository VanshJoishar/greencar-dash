#include "ecu_data.h"
#include "config.h"
#include <math.h>

static EcuData s_data;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

void ecu_init() {}

void ecu_publish(const EcuData& d) {
  portENTER_CRITICAL(&s_mux);
  s_data = d;
  portEXIT_CRITICAL(&s_mux);
}

void ecu_snapshot(EcuData& out) {
  portENTER_CRITICAL(&s_mux);
  out = s_data;
  portEXIT_CRITICAL(&s_mux);
}

bool ecu_linked(const EcuData& d, uint32_t nowMs) {
  return d.everRx && ecu_age_ms(nowMs, d.lastRxMs) < ECU_TIMEOUT_MS;
}

