#pragma once
#include <stdint.h>
#include "ui/limits.h"

// Settings that can be changed from the laptop app (desktop/greencar_config.py)
// without rebuilding the firmware. They are stored in the ESP32's flash (NVS);
// the values in config.h / limits.h / DEFAULT_DRIVERS are only the defaults.
//
// Read anywhere with cfg().  Change only through the USB protocol (config_link.cpp).

constexpr int MAX_DRIVERS = 8;          // fits the boot menu
constexpr int DRIVER_NAME_LEN = 24;     // including the terminating 0

struct LimitCfg {
  uint8_t enabled;
  float warnLow, warnHigh, critLow, critHigh, hysteresis;
};

struct Settings {
  // Drivers shown at boot; empty names are unused slots.
  char drivers[MAX_DRIVERS][DRIVER_NAME_LEN];
  // Shift lights
  int32_t rpmBarMax, rpmShiftWarn, rpmShiftFlash;
  // Warning limits for every channel (RPM uses the shift-light values).
  LimitCfg lim[(int)Channel::COUNT];
  // Fuel estimate
  float injFlowCcMin, injDeadMs, injBattCorr, injPulsesPerCycle, fuelCal, tankL;
  int32_t injBank1, injBank2;
  // Controls
  int32_t driverHoldMs, driverTimeoutS, eggHoldMs, secretHoldMs;
  // Logging
  int32_t sdRowMs;
  // Display units: 0 = metric, 1 = US. Added in settings version 2: keep it last.
  int32_t units;
};

void settings_begin();                 // load from flash (or defaults); call early in setup()
const Settings &cfg();                 // active settings
void settings_defaults(Settings &out);
// Checks a full settings set. Returns nullptr if OK, else a short reason.
const char *settings_validate(const Settings &s);
// Validates, stores to flash and applies immediately. Returns nullptr on success.
const char *settings_commit(const Settings &s);
int settings_driver_count();           // non-empty names, in order
const char *settings_driver(int i);    // i < settings_driver_count()
uint32_t settings_generation();        // goes up by one on every save (UI redraws when it changes)
