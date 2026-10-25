#pragma once
#include <stdint.h>
#include "settings/settings.h"

// Display units: metric (C, kPa, L) or US (F, psi, gal), chosen in the laptop app.
// Everything inside the dash stays metric: alarms, stored settings and SD logs.
// Only what is shown on screen, and what the laptop app sees, is converted.
namespace units {

enum Kind : uint8_t { NONE, TEMP, TEMP_DELTA, PRESS, VOL };

inline bool us() { return cfg().units != 0; }

// Metric value -> shown value.
inline float toShown(Kind k, float v, bool usUnits) {
  if (!usUnits) return v;
  switch (k) {
    case TEMP:       return v * 1.8f + 32.0f;
    case TEMP_DELTA: return v * 1.8f;          // a difference: no +32
    case PRESS:      return v * 0.1450377f;    // kPa -> psi
    case VOL:        return v * 0.2641720f;    // L -> US gal
    default:         return v;
  }
}

// Shown value -> metric value.
inline float fromShown(Kind k, float v, bool usUnits) {
  if (!usUnits) return v;
  switch (k) {
    case TEMP:       return (v - 32.0f) / 1.8f;
    case TEMP_DELTA: return v / 1.8f;
    case PRESS:      return v / 0.1450377f;
    case VOL:        return v / 0.2641720f;
    default:         return v;
  }
}

// Unit label for the laptop app.
inline const char *appLabel(Kind k, bool usUnits, const char *metric) {
  if (!usUnits) return metric;
  switch (k) {
    case TEMP: case TEMP_DELTA: return "F";
    case PRESS: return "psi";
    case VOL: return "gal";
    default: return metric;
  }
}

// Dash tiles.
inline float temp(float c)  { return toShown(TEMP, c, us()); }
inline float press(float k) { return toShown(PRESS, k, us()); }
inline float vol(float l)   { return toShown(VOL, l, us()); }
inline const char *tempUnit()  { return us() ? "F" : "C"; }
inline const char *pressUnit() { return us() ? "PSI" : "KPA"; }
inline const char *volUnit()   { return us() ? "GAL" : "L"; }
inline const char *flowUnit()  { return us() ? "GAL/H" : "L/H"; }

}  // namespace units
