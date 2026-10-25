#include "page_button.h"
#include "ioexp.h"
#include <Arduino.h>
#include "config.h"
#include "board/sd_bus.h"

namespace {
constexpr uint32_t POLL_INTERVAL_MS = 50;  // Reduce shared CH422G mode switching.
constexpr uint32_t DEBOUNCE_MS = 50;
bool ready = false;
bool lastRaw = false;
bool stable = false;
bool longFired = false;     // long press already reported for the current hold
uint32_t lastRead = 0;
uint32_t changedAt = 0;
uint32_t pressedAt = 0;
uint8_t failCount = 0;
}

bool page_button_begin() {
#if !ENABLE_PAGE_BUTTON
  ready = false;
  return false;  // button disabled in config.h: never touch the CH422G again
#endif
  bool pressed = false;
  ready = ioexp_read_di0(pressed);
  if (!ready) return false;
  lastRaw = pressed;
  stable = pressed;
  longFired = pressed;  // held at boot: ignore until released
  lastRead = millis();
  changedAt = lastRead;
  pressedAt = lastRead;
  failCount = 0;
  return true;
}

ButtonEvent page_button_poll(uint32_t longPressMs) {
  if (!ready) return ButtonEvent::NONE;
  uint32_t now = millis();
  if (now - lastRead < POLL_INTERVAL_MS) return ButtonEvent::NONE;
  lastRead = now;
  bool pressed = false;
  if (!sdbus_try_take()) return ButtonEvent::NONE;   // SD write in progress: poll next time
  const bool readOk = ioexp_read_di0(pressed);
  sdbus_give();
  if (!readOk) {
    if (++failCount >= 3) {
      ready = false; // Stop switching CH422G mode after repeated I2C errors.
      Serial.println("[BUTTON] CH422G read failed; button disabled");
    }
    return ButtonEvent::NONE;
  }
  failCount = 0;
  if (pressed != lastRaw) {
    lastRaw = pressed;
    changedAt = now;
  }

  // Debounced press / release edges.
  if (now - changedAt >= DEBOUNCE_MS && stable != pressed) {
    stable = pressed;
    if (stable) {                 // just pressed: start timing the hold
      pressedAt = now;
      longFired = false;
      return ButtonEvent::PRESSED;
    }
    // just released: a short press unless the hold already counted as long
    if (!longFired) return ButtonEvent::SHORT_PRESS;
    longFired = false;
    return ButtonEvent::NONE;
  }

  // Still held: report the long press once.
  if (stable && !longFired && now - pressedAt >= longPressMs) {
    longFired = true;
    return ButtonEvent::LONG_PRESS;
  }
  return ButtonEvent::NONE;
}
