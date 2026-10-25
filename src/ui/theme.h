#pragma once
#include <stdint.h>

// Deliberately no RGB565 macro: Arduino_GFX defines one already.
namespace col {
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
constexpr uint16_t BG = rgb(5, 7, 10);
constexpr uint16_t PANEL = rgb(17, 21, 28);
constexpr uint16_t PANEL_EDGE = rgb(40, 46, 57);
constexpr uint16_t FG = rgb(244, 247, 252);
constexpr uint16_t MUTED = rgb(149, 161, 177);
constexpr uint16_t SOFT = rgb(85, 95, 112);
constexpr uint16_t ACCENT = rgb(55, 194, 226);  // telemetry accent, cyan
constexpr uint16_t AMBER = rgb(143, 77, 13);
constexpr uint16_t AMBER_EDGE = rgb(242, 159, 56);
constexpr uint16_t ALERT_RED = rgb(194, 23, 41);
constexpr uint16_t RED_EDGE = rgb(255, 76, 83);
constexpr uint16_t STATUS_GREEN = rgb(52, 219, 155);
}
