// GreenCar Dash - entry point. Everything interesting lives in the folders:
//   board/  display, touch, IO expander      ecu/  CAN link, protocol decode, simulator
//   ui/     widgets + pages + page manager   config.h  all the knobs
#include <Arduino.h>
#include "config.h"
#include "board/display.h"
#include "board/touch.h"
#include "ecu/can_link.h"
#include "ecu/ecu_data.h"
#include "ecu/sim.h"
#include "ui/ui.h"
#include "board/page_button.h"
#include "board/rtc.h"
#include "logging/sd_logger.h"
#include "settings/settings.h"
#include "settings/config_link.h"
#include "settings/wifi_link.h"
#if ENABLE_WIFI_TELEMETRY
#include "telemetry/wifi_telemetry.h"
#endif

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("GreenCar Dash booting");
  Serial.println("MicroSquirt CAN: base ID 1512, 500 kbps");
  settings_begin();     // laptop-editable settings (drivers, limits, fuel...) from flash

  if (!display_begin()) {
    Serial.println("display init failed; firmware halted to avoid null graphics access");
    for (;;) delay(1000);
  }
  touch_begin();
  if (page_button_begin()) {
      Serial.println("[BUTTON] Page button ready");
  } else {
      Serial.println("[BUTTON] Input expander not found");
  }
  rtc_begin();          // real date/time for log files (PCF85063)
  sd_logger_begin();    // background SD logging; card can be inserted any time

ecu_init();

#if USE_SIM_DATA
  Serial.println("SIM MODE: fake engine data, CAN disabled");
#else
  can_begin();
#endif

  ui_begin();
}

void loop() {
  config_link_poll();   // laptop app commands over USB (settings, clock); see settings/config_link.h
  wifi_link_poll();     // the same over Wi-Fi when turned on from the driver menu, plus firmware updates
#if USE_SIM_DATA
  sim_update();
#endif
  ui_update();
#if ENABLE_WIFI_TELEMETRY
  // Start only after panel setup + 3-second logo + first race-page draw.
  static bool wifiAttempted = false;
  if (!wifiAttempted && millis() >= WIFI_AP_START_DELAY_MS) {
    wifiAttempted = true;
    Serial.println("[WIFI] Starting read-only telemetry hotspot...");
    wifi_telemetry::begin();
  }
  if (wifiAttempted) wifi_telemetry::update();
#endif

  // Passive diagnostic heartbeat: useful if the LCD shows color scrolling.
  // Check whether uptime rises normally or starts from zero again.
  static uint32_t lastDebug = 0;
  static uint32_t lastLoop = 0, worstLoopMs = 0;  // longest gap between loop() passes
  const uint32_t now = millis();
  if (lastLoop && now - lastLoop > worstLoopMs) worstLoopMs = now - lastLoop;
  lastLoop = now;
  if (STATUS_PRINT_MS > 0 && now - lastDebug >= STATUS_PRINT_MS) {
    lastDebug = now;
    Serial.println("========= SYSTEM STATUS =========");
    Serial.printf("Uptime: %lu ms\n", (unsigned long)now);
    Serial.printf("Free Heap: %u bytes\n", (unsigned int)ESP.getFreeHeap());
    Serial.printf("Free PSRAM: %u bytes\n", (unsigned int)ESP.getFreePsram());
#if USE_SIM_DATA
    Serial.println("Mode: SIMULATION");
#else
    Serial.println("Mode: REAL ECU");
#endif
    // UI speed: fps should be ~20, frame ms well under 50, worst loop gap under ~60.
    Serial.printf("UI: fps=%lu frame=%lums worstLoop=%lums\n",
                  (unsigned long)g_uiStats.fps, (unsigned long)g_uiStats.frameMs,
                  (unsigned long)worstLoopMs);
    worstLoopMs = 0;

    // ECU data age. Signed so a frame newer than 'now' shows as negative, not 4 billion.
    EcuData d;
    ecu_snapshot(d);
    const uint32_t t = millis();
    Serial.printf("ECU: everRx=%d age=%ldms groups=0x%02X rpm=%.0f tps=%.1f tpsAge=%ldms\n",
                  d.everRx ? 1 : 0, (long)(int32_t)(t - d.lastRxMs), d.groupMask,
                  (double)d.rpm, (double)d.tps, (long)(int32_t)(t - d.groupLastMs[0]));
#if !USE_SIM_DATA
    CanStats st{};
    can_get_stats(st);
    Serial.printf("CAN: started=%d state=%u rx/s=%lu total=%lu missed=%lu busErr=%lu rxErr=%lu txErr=%lu\n",
                  st.started ? 1 : 0, (unsigned)st.state, (unsigned long)st.rxPerSec,
                  (unsigned long)st.rxTotal, (unsigned long)st.rxMissed,
                  (unsigned long)st.busErrors, (unsigned long)st.rxErrCnt,
                  (unsigned long)st.txErrCnt);
    CanFrameInfo recent[6];
    const int n = can_get_recent(recent, 6);
    for (int i = 0; i < n; i++) {
      Serial.printf("  id=%lu count=%lu age=%ldms\n", (unsigned long)recent[i].id,
                    (unsigned long)recent[i].count, (long)(int32_t)(t - recent[i].lastMs));
    }
#endif
    Serial.println("=================================");
  }
  delay(1);
}
