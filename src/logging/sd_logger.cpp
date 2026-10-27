#include "logging/sd_logger.h"
#include "config.h"

#if !ENABLE_SD_LOG
void sd_logger_begin() {}
SdState sd_logger_state() { return SdState::OFF; }
void sd_logger_set_session(const char *, bool) {}
void sd_logger_push_frame(uint32_t, uint8_t, const uint8_t *, uint32_t) {}
#else

#include <Arduino.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include "board/ioexp.h"
#include "ecu/fuel.h"
#include "settings/settings.h"
#include "board/rtc.h"
#include "board/sd_bus.h"
#include "ecu/ecu_data.h"
#include "ecu/ms_protocol.h"

namespace {
// Waveshare ESP32-S3-Touch-LCD-4.3B TF slot: SPI on GPIO 11/12/13, CS = CH422G EXIO4.
constexpr int SD_MOSI = 11, SD_CLK = 12, SD_MISO = 13;
constexpr uint8_t SD_NO_CS_PIN = 255;     // CS is on the IO expander, held low

struct RawFrame { uint32_t ms; uint32_t id; uint8_t dlc; uint8_t data[8]; };

QueueHandle_t s_queue = nullptr;
volatile SdState s_state = SdState::NO_CARD;

// Buffered CSV output: lines collect in RAM and go to the card in big chunks.
struct Out {
  File f;
  char buf[4096];
  size_t n = 0;
  bool ok = true;

  void writeOut() {            // caller holds the SD bus lock
    if (n && f && f.write((const uint8_t *)buf, n) != n) ok = false;
    n = 0;
  }
  void put(const char *s, size_t len) {
    if (n + len > sizeof(buf)) {
      sdbus_take();
      writeOut();
      sdbus_give();
    }
    if (len > sizeof(buf)) len = sizeof(buf);
    memcpy(buf + n, s, len);
    n += len;
  }
  void put(const char *s) { put(s, strlen(s)); }
};

Out s_data, s_can;
bool s_mounted = false, s_open = false;
char s_driver[32] = "UNKNOWN";       // set by the driver menu (UI task)
char s_sessDriver[32] = "UNKNOWN";   // copy used by the open session (logger task)
portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t s_sessionGen = 0;   // +1 each time a driver is chosen
volatile bool s_configured = false;   // driver chosen at boot
volatile bool s_record = true;        // false: Test session, "don't record"
uint32_t s_sessionStartMs = 0;

// ---- formatting helpers ----
void fmt(char *dst, size_t len, bool valid, float v, int decimals) {
  if (!valid || !isfinite(v)) { dst[0] = 0; return; }
  snprintf(dst, len, "%.*f", decimals, (double)v);
}

bool groupFresh(const EcuData &d, int g, uint32_t now) {
  return (d.groupMask & (1u << g)) && ecu_age_ms(now, d.groupLastMs[g]) < ECU_TIMEOUT_MS;
}

// "2026-10-22 14:30:05.123" or "" if the real-time clock is unknown.
void wallClock(char *dst, size_t len, uint32_t ms) {
  struct tm t;
  if (!rtc_wall_time(ms, t)) { dst[0] = 0; return; }
  snprintf(dst, len, "%04d-%02d-%02d %02d:%02d:%02d.%03u", t.tm_year + 1900, t.tm_mon + 1,
           t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, (unsigned)(ms % 1000));
}

const char *idName(uint32_t id) {
  switch ((int32_t)id - MS_BASE_ID) {
    case 0: return "MS_DASH0 MAP/RPM/CLT/TPS";
    case 1: return "MS_DASH1 PW1/PW2/MAT/ADV";
    case 2: return "MS_DASH2 AFR_TGT/AFR/EGO";
    case 3: return "MS_DASH3 BATT/KNOCK";
    case 4: return "MS_DASH4 VSS/TC/LAUNCH";
    default: return "UNKNOWN";
  }
}

// Decoded values carried by one frame, e.g. "RPM=3200 MAP=45.2kPa ...".
void frameValues(const RawFrame &f, char *dst, size_t len) {
  EcuData t;
  dst[0] = 0;
  if (!ms_decode(f.id, f.data, f.dlc, t)) return;
  switch ((int32_t)f.id - MS_BASE_ID) {
    case 0: snprintf(dst, len, "MAP=%.1fkPa RPM=%.0f CLT=%.1fC TPS=%.1f%%", t.map, t.rpm, t.clt, t.tps); break;
    case 1: snprintf(dst, len, "PW1=%.3fms PW2=%.3fms MAT=%.1fC ADV=%.1fdeg", t.pw1, t.pw2, t.mat, t.advance); break;
    case 2: snprintf(dst, len, "AFR_TGT=%.1f AFR=%.1f EGO=%.1f%%", t.afrTarget1, t.afr1, t.egoCor1); break;
    case 3: snprintf(dst, len, "BATT=%.1fV KNOCK=%.1fdeg", t.batt, t.knock); break;
    default: break;
  }
}

// ---- session files ----
bool openSession(uint32_t now) {
  Preferences p;
  p.begin("sdlog", false);
  const uint32_t session = p.getUInt("session", 0) + 1;
  p.putUInt("session", session);
  p.end();

  portENTER_CRITICAL(&s_mux);
  memcpy(s_sessDriver, s_driver, sizeof(s_sessDriver));
  portEXIT_CRITICAL(&s_mux);

  char stamp[24] = "";
  struct tm t;
  if (rtc_wall_time(now, t))
    snprintf(stamp, sizeof(stamp), "_%04d-%02d-%02d_%02d%02d", t.tm_year + 1900, t.tm_mon + 1,
             t.tm_mday, t.tm_hour, t.tm_min);
  // Driver name for the filename: letters/digits, spaces become underscores.
  char who[32];
  size_t w = 0;
  for (const char *p = s_sessDriver; *p && w < sizeof(who) - 1; p++)
    who[w++] = isalnum((unsigned char)*p) ? *p : '_';
  who[w] = 0;
  char dataPath[96], canPath[96];
  snprintf(dataPath, sizeof(dataPath), "/logs/S%04lu%s_%s_data.csv", (unsigned long)session, stamp, who);
  snprintf(canPath, sizeof(canPath), "/logs/S%04lu%s_%s_can.csv", (unsigned long)session, stamp, who);

  sdbus_take();
  if (!SD.exists("/logs")) SD.mkdir("/logs");
  s_data.f = SD.open(dataPath, FILE_WRITE);
  s_can.f = SD.open(canPath, FILE_WRITE);
  sdbus_give();
  if (!s_data.f || !s_can.f) return false;

  s_data.n = s_can.n = 0;
  s_data.ok = s_can.ok = true;
  s_sessionStartMs = now;
  s_data.put("time_s,datetime,driver,ecu_online,rpm,map_kpa,tps_pct,coolant_c,intake_c,advance_deg,"
             "pw1_ms,pw2_ms,afr,afr_target,ego_cor_pct,battery_v,knock_deg,"
             "fuel_used_l,fuel_flow_lph,inj_duty_pct\n");
  s_can.put("time_s,datetime,driver,id,id_hex,id_name,dlc,data_hex,values\n");
  Serial.printf("[SD] Logging session %lu: %s\n", (unsigned long)session, dataPath);
  return true;
}

void closeSession() {
  sdbus_take();
  s_data.writeOut(); s_can.writeOut();
  if (s_data.f) s_data.f.close();
  if (s_can.f) s_can.f.close();
  sdbus_give();
  s_open = false;
}

void unmount(SdState why) {
  if (s_open) closeSession();
  sdbus_take();
  SD.end();
  sdbus_give();
  s_mounted = false;
  s_state = why;
}

void writeDataRow(const EcuData &d, uint32_t now) {
  const bool linked = ecu_linked(d, now);
  const bool g0 = groupFresh(d, 0, now), g1 = groupFresh(d, 1, now);
  const bool g2 = groupFresh(d, 2, now), g3 = groupFresh(d, 3, now);
  char wc[32], v[14][16];
  wallClock(wc, sizeof(wc), now);
  fmt(v[0], 16, g0, d.rpm, 0);        fmt(v[1], 16, g0, d.map, 1);
  fmt(v[2], 16, g0, d.tps, 1);        fmt(v[3], 16, g0, d.clt, 1);
  fmt(v[4], 16, g1, d.mat, 1);        fmt(v[5], 16, g1, d.advance, 1);
  fmt(v[6], 16, g1, d.pw1, 3);        fmt(v[7], 16, g1, d.pw2, 3);
  fmt(v[8], 16, g2, d.afr1, 1);       fmt(v[9], 16, g2, d.afrTarget1, 1);
  fmt(v[10], 16, g2, d.egoCor1, 1);   fmt(v[11], 16, g3, d.batt, 1);
  fmt(v[12], 16, g3, d.knock, 1);
  // Fuel estimate (ecu/fuel.h): total always, flow/duty only while data is fresh.
  FuelStats fs;
  fuel_get(fs);
  char fu[16], ff[16] = "", fd[16] = "";
  snprintf(fu, sizeof(fu), "%.3f", (double)fs.usedL);
  if (fs.valid) {
    snprintf(ff, sizeof(ff), "%.2f", (double)fs.flowLph);
    snprintf(fd, sizeof(fd), "%.1f", (double)fs.dutyPct);
  }
  char line[320];
  const int n = snprintf(line, sizeof(line), "%.3f,%s,%s,%d,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s\n",
                         (now - s_sessionStartMs) / 1000.0, wc, s_sessDriver, linked ? 1 : 0, v[0], v[1], v[2],
                         v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], fu, ff, fd);
  if (n > 0) s_data.put(line, (size_t)n < sizeof(line) ? n : sizeof(line) - 1);
}

void writeCanRow(const RawFrame &f) {
  char wc[32], hex[32] = "", vals[96];
  wallClock(wc, sizeof(wc), f.ms);
  int o = 0;
  for (int i = 0; i < f.dlc && i < 8; i++) o += snprintf(hex + o, sizeof(hex) - o, i ? " %02X" : "%02X", f.data[i]);
  frameValues(f, vals, sizeof(vals));
  char line[256];
  const int n = snprintf(line, sizeof(line), "%.3f,%s,%s,%lu,0x%03lX,%s,%u,%s,%s\n",
                         (int32_t)(f.ms - s_sessionStartMs) / 1000.0, wc, s_sessDriver, (unsigned long)f.id,
                         (unsigned long)f.id, idName(f.id), f.dlc, hex, vals);
  if (n > 0) s_can.put(line, (size_t)n < sizeof(line) ? n : sizeof(line) - 1);
}

void loggerTask(void *) {
  uint32_t lastMountTry = 0, lastRow = 0, lastFlush = 0, seenGen = 0;
  RawFrame f;
  for (;;) {
    const uint32_t now = millis();

    // ---- card detection: try to mount every SD_RETRY_MS ----
    if (!s_mounted) {
      while (xQueueReceive(s_queue, &f, 0) == pdTRUE) {}   // nothing to log into
      if (lastMountTry == 0 || now - lastMountTry >= SD_RETRY_MS) {
        lastMountTry = now;
        // Not locked: a button poll during mounting can only make this attempt
        // fail (it is retried), and locking would block the button for ~0.5 s.
        s_mounted = SD.begin(SD_NO_CS_PIN, SPI, SD_SPI_HZ, "/sd", 4);
        if (!s_mounted) SD.end();
        s_state = s_mounted ? SdState::READY : SdState::NO_CARD;
        if (s_mounted) Serial.printf("[SD] Card mounted, %llu MB\n", SD.cardSize() / (1024ULL * 1024ULL));
      }
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }

    EcuData d;
    ecu_snapshot(d);
    const uint32_t t = millis();

    // ---- driver changed from the menu mid-session: close the files, start new ones ----
    if (s_sessionGen != seenGen) {
      seenGen = s_sessionGen;
      if (s_open) {
        closeSession();
        Serial.println("[SD] Driver changed: session closed");
      }
      s_state = SdState::READY;
    }

    // ---- a session starts when ECU data first arrives (after the driver is chosen) ----
    if (!s_open) {
      if (s_configured && !s_record) s_state = SdState::NOT_RECORDING;
      if (s_configured && s_record && ecu_linked(d, t)) {
        s_open = openSession(t);
        if (!s_open) { unmount(SdState::ERROR); continue; }
        s_state = SdState::LOGGING;
        lastRow = lastFlush = t;
      } else {
        while (xQueueReceive(s_queue, &f, 0) == pdTRUE) {}
        vTaskDelay(pdMS_TO_TICKS(50));
        continue;
      }
    }

    const uint32_t rowMs = (uint32_t)cfg().sdRowMs;
    if (t - lastRow >= rowMs) {
      lastRow += rowMs;
      if (t - lastRow >= rowMs) lastRow = t;   // fell behind: don't burst
      writeDataRow(d, t);
    }
    while (xQueueReceive(s_queue, &f, 0) == pdTRUE) writeCanRow(f);

    if (t - lastFlush >= SD_FLUSH_MS) {
      lastFlush = t;
      sdbus_take();
      s_data.writeOut(); s_can.writeOut();
      s_data.f.flush(); s_can.f.flush();               // updates file size on the card
      sdbus_give();
    }
    if (!s_data.ok || !s_can.ok) {                     // card pulled or write error
      Serial.println("[SD] Write failed; card removed? Will retry.");
      unmount(SdState::ERROR);
      continue;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
}  // namespace

void sd_logger_begin() {
  sdbus_init();
  // ~2 s of frames at a 100 Hz dash broadcast (500 frames/s), so a slow SD write never drops any.
  s_queue = xQueueCreate(1024, sizeof(RawFrame));
  ioexp_set(EXIO_SD_CS, false);                         // select the card permanently
  SPI.setHwCs(false);
  SPI.begin(SD_CLK, SD_MISO, SD_MOSI, -1);
  // Core 0 next to the CAN task, at lower priority so CAN reception always wins.
  xTaskCreatePinnedToCore(loggerTask, "sdlog", 8192, nullptr, 2, nullptr, 0);
}

SdState sd_logger_state() { return s_state; }

void sd_logger_set_session(const char *driver, bool record) {
  portENTER_CRITICAL(&s_mux);
  strncpy(s_driver, driver, sizeof(s_driver) - 1);
  s_driver[sizeof(s_driver) - 1] = 0;
  portEXIT_CRITICAL(&s_mux);
  s_record = record;
  s_sessionGen = s_sessionGen + 1;   // a new session for this driver
  s_configured = true;   // set last: the logger task checks this flag first
}

void sd_logger_push_frame(uint32_t id, uint8_t dlc, const uint8_t *data, uint32_t ms) {
  if (!s_queue || !s_open) return;
  RawFrame f;
  f.ms = ms;
  f.id = id;
  f.dlc = dlc > 8 ? 8 : dlc;
  memcpy(f.data, data, 8);
  xQueueSend(s_queue, &f, 0);                           // drop if full rather than block CAN
}

#endif  // ENABLE_SD_LOG
