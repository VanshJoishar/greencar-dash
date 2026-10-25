#include "can_link.h"
#include "config.h"
#include "ecu_data.h"
#include "ms_protocol.h"
#include "fuel.h"
#include "driver/twai.h"
#include "logging/sd_logger.h"

#define MAX_RECENT 16

static CanFrameInfo s_recent[MAX_RECENT];
static int          s_nRecent = 0;
static CanStats     s_stats;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

static void trackFrame(const twai_message_t& m, uint32_t now) {
  portENTER_CRITICAL(&s_mux);
  int idx = -1;
  for (int i = 0; i < s_nRecent; i++) if (s_recent[i].id == m.identifier) { idx = i; break; }
  if (idx < 0 && s_nRecent < MAX_RECENT) { idx = s_nRecent++; s_recent[idx].count = 0; }
  if (idx >= 0) {
    CanFrameInfo& f = s_recent[idx];
    f.id = m.identifier;
    f.dlc = m.data_length_code;
    memcpy(f.data, m.data, 8);
    f.lastMs = now;
    f.count++;
  }
  portEXIT_CRITICAL(&s_mux);
}

static void canTask(void*) {
  twai_message_t m;
  EcuData work;
  uint32_t secStart = millis();
  uint32_t secCount = 0;

  for (;;) {
    if (twai_receive(&m, pdMS_TO_TICKS(50)) == ESP_OK) {
      uint32_t now = millis();
      secCount++;
      portENTER_CRITICAL(&s_mux);
      s_stats.rxTotal++;
      portEXIT_CRITICAL(&s_mux);
      if (!m.extd && !m.rtr) {
        trackFrame(m, now);
        sd_logger_push_frame(m.identifier, m.data_length_code, m.data, now);
        if (ms_decode(m.identifier, m.data, m.data_length_code, work)) {
          ecu_mark_group(work, (uint8_t)(m.identifier - MS_BASE_ID), now);
          ecu_publish(work);
          fuel_update(work, now);
        }
      }
    }

    uint32_t now = millis();
    if (now - secStart >= 1000) {
      portENTER_CRITICAL(&s_mux);
      s_stats.rxPerSec = secCount;
      portEXIT_CRITICAL(&s_mux);
      secCount = 0;
      secStart = now;

      twai_status_info_t si;
      if (twai_get_status_info(&si) == ESP_OK) {
        portENTER_CRITICAL(&s_mux);
        s_stats.state = (uint8_t)si.state;
        s_stats.rxMissed = si.rx_missed_count;
        s_stats.busErrors = si.bus_error_count;
        s_stats.txErrCnt = si.tx_error_counter;
        s_stats.rxErrCnt = si.rx_error_counter;
        portEXIT_CRITICAL(&s_mux);
        if (si.state == TWAI_STATE_BUS_OFF) twai_initiate_recovery();
        else if (si.state == TWAI_STATE_STOPPED) twai_start();
      }
    }
  }
}

bool can_begin() {
  // NORMAL mode on purpose: with only the ECU and this display on the bus,
  // somebody has to ACK the ECU's frames. We never transmit anything.
  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)CAN_TX_PIN, (gpio_num_t)CAN_RX_PIN, TWAI_MODE_NORMAL);
  g.rx_queue_len = 64;

#if CAN_BITRATE_KBPS == 1000
  twai_timing_config_t t = TWAI_TIMING_CONFIG_1MBITS();
#elif CAN_BITRATE_KBPS == 250
  twai_timing_config_t t = TWAI_TIMING_CONFIG_250KBITS();
#elif CAN_BITRATE_KBPS == 125
  twai_timing_config_t t = TWAI_TIMING_CONFIG_125KBITS();
#else
  twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();
#endif
  twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();

  portENTER_CRITICAL(&s_mux);
  memset(&s_stats, 0, sizeof(s_stats));
  portEXIT_CRITICAL(&s_mux);
  if (twai_driver_install(&g, &t, &f) != ESP_OK) { Serial.println("CAN: driver install failed"); return false; }
  if (twai_start() != ESP_OK)                    { Serial.println("CAN: start failed");          return false; }
  portENTER_CRITICAL(&s_mux);
  s_stats.started = true;
  portEXIT_CRITICAL(&s_mux);
  xTaskCreatePinnedToCore(canTask, "can", 4096, nullptr, 5, nullptr, 0);
  Serial.println("CAN: running");
  return true;
}

void can_get_stats(CanStats& out) {
  portENTER_CRITICAL(&s_mux);
  out = s_stats;
  portEXIT_CRITICAL(&s_mux);
}

int can_get_recent(CanFrameInfo* dst, int maxN) {
  portENTER_CRITICAL(&s_mux);
  int n = s_nRecent < maxN ? s_nRecent : maxN;
  for (int i = 0; i < n; i++) dst[i] = s_recent[i];
  portEXIT_CRITICAL(&s_mux);
  for (int i = 1; i < n; i++) {           // insertion sort by ID
    CanFrameInfo k = dst[i];
    int j = i - 1;
    while (j >= 0 && dst[j].id > k.id) { dst[j + 1] = dst[j]; j--; }
    dst[j + 1] = k;
  }
  return n;
}
