// Minimal GT911 capacitive touch driver (polling, single point). ~50 lines on
// purpose: no touch library needed.
#include "touch.h"
#include <Wire.h>

static uint8_t s_addr = 0;
static bool    s_down = false;
static uint32_t s_lastTap = 0;

static bool readReg(uint16_t reg, uint8_t* buf, uint8_t n) {
  Wire.beginTransmission(s_addr);
  Wire.write((uint8_t)(reg >> 8));
  Wire.write((uint8_t)(reg & 0xFF));
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)s_addr, (uint8_t)n) != n) return false;
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

static void writeReg8(uint16_t reg, uint8_t v) {
  Wire.beginTransmission(s_addr);
  Wire.write((uint8_t)(reg >> 8));
  Wire.write((uint8_t)(reg & 0xFF));
  Wire.write(v);
  Wire.endTransmission();
}

bool touch_begin() {
  const uint8_t cand[2] = {0x5D, 0x14};
  for (int i = 0; i < 2; i++) {
    Wire.beginTransmission(cand[i]);
    if (Wire.endTransmission() == 0) {
      s_addr = cand[i];
      Serial.printf("GT911 found at 0x%02X\n", s_addr);
      return true;
    }
  }
  Serial.println("GT911 not found (touch disabled)");
  return false;
}

bool touch_tap(int16_t& x, int16_t& y) {
  if (!s_addr) return false;
  uint8_t st;
  if (!readReg(0x814E, &st, 1)) return false;
  if (!(st & 0x80)) return false;                 // no fresh data

  bool tap = false;
  uint8_t n = st & 0x0F;
  if (n > 0) {
    uint8_t b[5];
    if (readReg(0x814F, b, 5)) {
      x = b[1] | (b[2] << 8);
      y = b[3] | (b[4] << 8);
      uint32_t now = millis();
      if (!s_down && now - s_lastTap > 150) { tap = true; s_lastTap = now; }
      s_down = true;
    }
  } else {
    s_down = false;
  }
  writeReg8(0x814E, 0);                           // acknowledge
  return tap;
}
