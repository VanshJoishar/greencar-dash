#pragma once
#include <stdint.h>
#include "config.h"

// EDIT THRESHOLDS HERE. Values are display units: Celsius, kPa, volts, %, ms.
// These are illustrative software defaults, NOT validated Ninja 650 safety limits.
// Off by default means the channel still supports all four thresholds, but must
// be calibrated before it can trigger an engine fault warning.

enum class Channel : uint8_t {
  RPM, TPS, MAP, COOLANT, AFR, BATTERY, INTAKE, BARO, ADVANCE, INJ_PW,
  FUEL_USED, FUEL_FLOW, FUEL_AVG, INJ_DUTY, FUEL_LEFT, FUEL_TIME, RUN_TIME, PEAK_DUTY,
  RX_RATE, RX_TOTAL, RX_ERRORS, TX_ERRORS, BUS_ERRORS, MISSED, UI_FPS, FRAME_MS,
  COUNT
};

struct Limits {
  bool enabled;
  float warnLow, warnHigh;
  float critLow, critHigh;
  float hysteresis;
};

namespace limits {
constexpr float N = -1e9f; // use N as disabled lower bound
constexpr float P = 1e9f;  // use P as disabled upper bound
// For fixed signals, customize these values after verifying ECU scaling.
constexpr Limits RPM      { true, N,  RPM_SHIFT_WARN, N, RPM_SHIFT_FLASH, 100 };
constexpr Limits TPS      { false, N, 100,   N, 100,   2.0f };  // WOT is normal!
constexpr Limits MAP      { false, N, 100,   N, 105,   3.0f };  // load dependent
constexpr Limits COOLANT  { true, N,  98,    N, 105,   2.0f };
constexpr Limits AFR      { false, 11.5f, 15.2f, 10.5f, 16.5f, 0.2f }; // load dependent
constexpr Limits BATTERY  { true, 12.0f, 14.9f, 11.7f, 15.3f, 0.2f };
constexpr Limits INTAKE   { true, N,  48,    N,  60,   2.0f };
constexpr Limits BARO     { false, 75, 110,  70, 115,  1.0f }; // weather/altitude
constexpr Limits ADVANCE  { false, N, 40,    N,  50,   1.0f }; // tuning dependent
constexpr Limits INJ_PW   { false, N, 15,    N,  18,   0.3f }; // load dependent
// Fuel page (estimated from injector PW, see ecu/fuel.h).
constexpr Limits FUEL_USED{ false, N, P,     N, P,     0 };
constexpr Limits FUEL_FLOW{ false, N, P,     N, P,     0 };
constexpr Limits FUEL_AVG { false, N, P,     N, P,     0 };
// Above ~85% the injectors are near max flow: the engine can go lean at high load.
constexpr Limits INJ_DUTY { true, N, 85,    N, 95,    2.0f };
constexpr Limits FUEL_LEFT{ true, 1.0f, P,  0.5f, P,  0.05f }; // litres; needs FUEL_TANK_L
constexpr Limits FUEL_TIME{ true, 5, P,     2, P,     0.5f };  // minutes at average burn
constexpr Limits RUN_TIME { false, N, P,    N, P,     0 };
constexpr Limits PEAK_DUTY{ false, N, P,    N, P,     0 };     // shown only, no alarm
// Diagnostics counters: indicate abnormal growth, not physical safety limits.
constexpr Limits RX_RATE  { false, 1, P,     0, P,     1.0f };
constexpr Limits RX_TOTAL { false, N, P,     N, P,     0 };
constexpr Limits RX_ERRORS{ true, N, 0.5f,  N, 10,    0 };
constexpr Limits TX_ERRORS{ true, N, 0.5f,  N, 10,    0 };
constexpr Limits BUS_ERRORS{true, N, 0.5f,  N, 5,     0 };
constexpr Limits MISSED   { true, N, 0.5f,  N, 10,    0 };
constexpr Limits UI_FPS   { true, 12, P,     8, P,     2.0f }; // intentional 20 FPS cap
constexpr Limits FRAME_MS { true, N, 45,    N, 100,    3.0f };
constexpr Limits ALL[] = {
  RPM, TPS, MAP, COOLANT, AFR, BATTERY, INTAKE, BARO, ADVANCE, INJ_PW,
  FUEL_USED, FUEL_FLOW, FUEL_AVG, INJ_DUTY, FUEL_LEFT, FUEL_TIME, RUN_TIME, PEAK_DUTY,
  RX_RATE, RX_TOTAL, RX_ERRORS, TX_ERRORS, BUS_ERRORS, MISSED, UI_FPS, FRAME_MS
};
static_assert(sizeof(ALL) / sizeof(ALL[0]) == (int)Channel::COUNT, "limits::ALL must match Channel");
constexpr uint32_t FLASH_HALF_PERIOD_MS = 220; // 2.27 complete flashes/sec
}
