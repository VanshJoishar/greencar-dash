#include "ioexp.h"
#include "config.h"
#include <Wire.h>

static uint8_t s_out = 0;

static bool wr(uint8_t addr, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool ioexp_begin() {
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, 400000);
  Wire.setTimeOut(20);
  if (!wr(0x24, 0x01)) return false;  // IO0-7 output mode
  ioexp_write(0x00);
  return true;
}

void ioexp_write(uint8_t mask) {
  s_out = mask;
  wr(0x38, s_out);
}

void ioexp_set(uint8_t bit, bool level) {
  if (level) s_out |= (1 << bit);
  else       s_out &= ~(1 << bit);
  wr(0x38, s_out);
}

bool ioexp_read_di0(bool &active) {
  // The CH422G IO0-7 share one direction mode. The Waveshare 4.3B routes
  // isolated DI0 to IO0, and display/backlight/reset controls to other IOs.
  // Release IO output drivers momentarily, sample register at 0x26, then
  // immediately re-enable outputs and restore their previous latch values.
  // This is hardware-sensitive: bench test for any display/touch anomalies.
  bool switched = wr(0x24, 0x00);
  uint8_t pins = 0;
  bool sampled = false;
  if (switched && Wire.requestFrom((uint8_t)0x26, (uint8_t)1) == 1) {
    pins = (uint8_t)Wire.read();
    sampled = true;
  }
  bool restoredMode = wr(0x24, 0x01);
  bool restoredOut = wr(0x38, s_out);
  if (!(switched && sampled && restoredMode && restoredOut)) return false;
  // Isolated dry-contact DI0 expected to become LOW when shorted to GND.
  active = (pins & 0x01) == 0;
  return true;
}
