#include "board/rtc.h"
#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <stdio.h>
#include <string.h>

namespace {
constexpr uint8_t ADDR = 0x51;
constexpr uint8_t REG_SECONDS = 0x04;   // seconds..years: 0x04..0x0A, BCD

bool s_valid = false;
time_t s_bootEpoch = 0;      // wall-clock time (treated as UTC) at s_bootMillis
uint32_t s_bootMillis = 0;

uint8_t bcd2bin(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
uint8_t bin2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

bool readRegs(struct tm &t, bool &oscStopped) {
  Wire.beginTransmission(ADDR);
  Wire.write(REG_SECONDS);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(ADDR, (uint8_t)7) != 7) return false;
  uint8_t r[7];
  for (int i = 0; i < 7; i++) r[i] = Wire.read();
  oscStopped = r[0] & 0x80;              // OS flag: clock integrity not guaranteed
  memset(&t, 0, sizeof(t));
  t.tm_sec = bcd2bin(r[0] & 0x7F);
  t.tm_min = bcd2bin(r[1] & 0x7F);
  t.tm_hour = bcd2bin(r[2] & 0x3F);
  t.tm_mday = bcd2bin(r[3] & 0x3F);
  t.tm_wday = r[4] & 0x07;
  t.tm_mon = bcd2bin(r[5] & 0x1F) - 1;
  t.tm_year = bcd2bin(r[6]) + 100;       // 2000-based
  return true;
}

bool writeRegs(const struct tm &t) {
  Wire.beginTransmission(ADDR);
  Wire.write(REG_SECONDS);
  Wire.write(bin2bcd(t.tm_sec) & 0x7F);  // writing clears the OS flag
  Wire.write(bin2bcd(t.tm_min));
  Wire.write(bin2bcd(t.tm_hour));
  Wire.write(bin2bcd(t.tm_mday));
  Wire.write(t.tm_wday & 0x07);
  Wire.write(bin2bcd(t.tm_mon + 1));
  Wire.write(bin2bcd(t.tm_year - 100));
  return Wire.endTransmission() == 0;
}

// Portable UTC mktime (no time zone handling on the ESP32 needed).
time_t toEpoch(struct tm t) {
  setenv("TZ", "UTC0", 1);
  tzset();
  return mktime(&t);
}

bool buildTime(struct tm &t) {
  static const char *months = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char mon[4] = {0};
  int day, year, h, m, s;
  if (sscanf(__DATE__, "%3s %d %d", mon, &day, &year) != 3) return false;
  if (sscanf(__TIME__, "%d:%d:%d", &h, &m, &s) != 3) return false;
  const char *p = strstr(months, mon);
  if (!p) return false;
  memset(&t, 0, sizeof(t));
  t.tm_year = year - 1900; t.tm_mon = (int)(p - months) / 3; t.tm_mday = day;
  t.tm_hour = h; t.tm_min = m; t.tm_sec = s;
  return true;
}

void setBase(const struct tm &t) {
  s_bootEpoch = toEpoch(t);
  s_bootMillis = millis();
  s_valid = true;
}
}  // namespace

bool rtc_begin() {
  struct tm t;
  bool stopped = true;
  if (!readRegs(t, stopped)) {
    Serial.println("[RTC] PCF85063 not found; log timestamps will be relative only");
    return false;
  }
  if (!stopped && t.tm_year >= 124) {    // running and plausible (2024+)
    setBase(t);
    Serial.printf("[RTC] %04d-%02d-%02d %02d:%02d:%02d\n", t.tm_year + 1900, t.tm_mon + 1,
                  t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
    return true;
  }
  // Clock lost its time. Use the firmware build time once per build (i.e. right
  // after flashing); after that a lost clock means "time unknown".
  Preferences p;
  p.begin("rtc", false);
  const String stamp = String(__DATE__ " " __TIME__);
  const bool used = p.getString("build", "") == stamp;
  if (!used && buildTime(t) && writeRegs(t)) {
    p.putString("build", stamp);
    setBase(t);
    Serial.println("[RTC] Clock was reset; set to firmware build time. Send 'T YYYY-MM-DD HH:MM:SS' to correct.");
  } else {
    Serial.println("[RTC] Time unknown. Send 'T YYYY-MM-DD HH:MM:SS' over serial to set it.");
  }
  p.end();
  return s_valid;
}

bool rtc_valid() { return s_valid; }

bool rtc_wall_time(uint32_t atMillis, struct tm &out) {
  if (!s_valid) return false;
  const time_t t = s_bootEpoch + (time_t)((int32_t)(atMillis - s_bootMillis) / 1000);
  gmtime_r(&t, &out);
  return true;
}

bool rtc_set(const struct tm &t) {
  if (!writeRegs(t)) return false;
  setBase(t);
  return true;
}

