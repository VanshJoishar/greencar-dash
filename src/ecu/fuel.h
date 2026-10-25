#pragma once
#include <stdint.h>
#include "ecu/ecu_data.h"

// Fuel used, estimated from injector pulse width and RPM (no flow sensor needed):
//   fuel/s = (PW - opening time) x injector flow x pulses per second x injectors
// Injector settings: laptop app (Fuel tab), defaults in config.h; must match TunerStudio.
// Calibrate once: after a run, calibration factor = litres actually refilled / litres shown.
// Totals cover this power-on only (they restart at 0 every boot).
struct FuelStats {
  bool  valid;        // fresh RPM + PW data right now
  float usedL;        // fuel used this power-on, litres
  float flowLph;      // live fuel flow, litres/hour (smoothed)
  float avgLph;       // average flow while the engine was running
  float dutyPct;      // injector duty cycle (time held open), busiest bank
  float peakDutyPct;  // highest duty seen this power-on
  float runSec;       // engine running time this power-on
  bool  tankKnown;    // tank size set
  float leftL;        // tank size - usedL (assumes a full tank at power-on)
  float minutesLeft;  // leftL at the average burn rate; < 0 = not enough data yet
};

void fuel_update(const EcuData &d, uint32_t nowMs);   // call after every decoded ECU frame
void fuel_get(FuelStats &out);                        // thread-safe copy for UI / logger
