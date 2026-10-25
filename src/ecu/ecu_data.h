#pragma once
#include <Arduino.h>

// Everything the dashboard knows about the engine. Units: kPa, degC, V, %, ms.
struct EcuData {
  // broadcast group 0
  float seconds = 0, pw1 = 0, pw2 = 0, rpm = 0;
  // group 1
  float advance = 0, afrTarget1 = 0, afrTarget2 = 0;
  uint8_t squirt = 0, engine = 0;
  // group 2
  float baro = 0, map = 0, mat = 0, clt = 0;
  // group 3
  float tps = 0, batt = 0, afr1 = 0, afr2 = 0;
  // group 4
  float knock = 0, egoCor1 = 0, egoCor2 = 0, airCor = 0;
  // group 5
  float warmCor = 0, tpsAccel = 0, tpsFuelCut = 0, baroCor = 0;

  // Simplified Dash Broadcasting (base ID + 0..4).
  // Timestamp and bitmask track each group's independent freshness.
  uint32_t groupLastMs[5] = {};
  uint8_t groupMask = 0;
  uint32_t lastRxMs = 0;   // millis() of the last decoded ECU frame
  bool everRx = false;
};

// Age of a timestamp in ms. The CAN task runs on the other core, so a frame can be
// stamped a moment *after* the UI read millis(). Plain unsigned subtraction would
// then give ~4 billion ms and falsely report "NO ECU DATA"; treat that as age 0.
inline uint32_t ecu_age_ms(uint32_t nowMs, uint32_t stampMs) {
  const int32_t age = (int32_t)(nowMs - stampMs);
  return age < 0 ? 0 : (uint32_t)age;
}

void ecu_init();
void ecu_publish(const EcuData& d);          // called by the CAN task / simulator
void ecu_snapshot(EcuData& out);             // called by the UI (thread-safe copy)
bool ecu_linked(const EcuData& d, uint32_t nowMs);

// Mark group reception only after a successful decode; group is 0..4.
void ecu_mark_group(EcuData& d, uint8_t group, uint32_t nowMs);
// False for missing/stale group, unsupported channel, or non-finite value.
// Uses the same Channel enum as the UI without creating a circular dependency.
#include "ui/limits.h"
bool ecu_channel_valid(const EcuData& d, Channel channel, uint32_t nowMs);
