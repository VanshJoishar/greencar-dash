#include "settings/settings.h"
#include "config.h"
#include "ui/alarms.h"
#include <Arduino.h>
#include <Preferences.h>
#include <stddef.h>
#include <string.h>

namespace {
// Bump when the Settings layout changes. Version 1 = the same layout without `units`
// at the end; it is still loaded (see settings_begin) so nobody loses their drivers.
constexpr uint16_t SETTINGS_VERSION = 2;

const char *const DEFAULT_DRIVERS[] = {
  "Vansh Joishar", "Erick Palka", "Riley Ferris", "Driver 1", "Driver 2", "Driver 3", "Test",
};

Settings s_active;
volatile uint32_t s_generation = 0;
portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

bool isOff(float v) { return v <= limits::N || v >= limits::P; }

// Push limits into the alarm engine. RPM limits follow the shift lights.
void apply(const Settings &s) {
  for (int i = 0; i < (int)Channel::COUNT; i++) {
    const LimitCfg &c = s.lim[i];
    alarms_set_limits((Channel)i, Limits{c.enabled != 0, c.warnLow, c.warnHigh, c.critLow, c.critHigh, c.hysteresis});
  }
  alarms_set_limits(Channel::RPM, Limits{true, limits::N, (float)s.rpmShiftWarn, limits::N, (float)s.rpmShiftFlash, 100});
}

bool nameOk(const char *n) {
  for (const char *p = n; *p; p++) {
    const char c = *p;
    // Letters, digits, space and . - ' only: no commas/quotes that would break the CSV.
    if (!(isalnum((unsigned char)c) || c == ' ' || c == '.' || c == '-' || c == '\'')) return false;
  }
  return true;
}
}  // namespace

void settings_defaults(Settings &s) {
  memset(&s, 0, sizeof(s));
  for (size_t i = 0; i < sizeof(DEFAULT_DRIVERS) / sizeof(DEFAULT_DRIVERS[0]) && i < MAX_DRIVERS; i++)
    strncpy(s.drivers[i], DEFAULT_DRIVERS[i], DRIVER_NAME_LEN - 1);
  s.rpmBarMax = RPM_BAR_MAX;
  s.rpmShiftWarn = RPM_SHIFT_WARN;
  s.rpmShiftFlash = RPM_SHIFT_FLASH;
  for (int i = 0; i < (int)Channel::COUNT; i++) {
    const Limits &l = limits::ALL[i];
    s.lim[i] = LimitCfg{(uint8_t)(l.enabled ? 1 : 0), l.warnLow, l.warnHigh, l.critLow, l.critHigh, l.hysteresis};
  }
  s.injFlowCcMin = INJECTOR_FLOW_CC_MIN;
  s.injDeadMs = INJECTOR_DEAD_TIME_MS;
  s.injBattCorr = INJECTOR_BATT_CORR;
  s.injPulsesPerCycle = INJ_PULSES_PER_CYCLE;
  s.fuelCal = FUEL_CAL_FACTOR;
  s.tankL = FUEL_TANK_L;
  s.injBank1 = INJECTORS_BANK1;
  s.injBank2 = INJECTORS_BANK2;
  s.driverHoldMs = DRIVER_LONG_PRESS_MS;
  s.driverTimeoutS = DRIVER_SELECT_TIMEOUT_MS / 1000;
  s.eggHoldMs = EGG_LONG_PRESS_MS;
  s.secretHoldMs = SECRET_LONG_PRESS_MS;
  s.sdRowMs = SD_LOG_ROW_MS;
  s.units = DISPLAY_UNITS_US;
}

const char *settings_validate(const Settings &s) {
  int names = 0;
  for (int i = 0; i < MAX_DRIVERS; i++) {
    if (memchr(s.drivers[i], 0, DRIVER_NAME_LEN) == nullptr) return "driver name too long";
    if (!nameOk(s.drivers[i])) return "driver names: letters, digits, space . - ' only";
    if (s.drivers[i][0]) names++;
  }
  if (names == 0) return "at least one driver name is needed";
  if (s.rpmBarMax < 3000 || s.rpmBarMax > 20000) return "RPM bar max must be 3000-20000";
  if (s.rpmShiftWarn < 1000 || s.rpmShiftWarn >= s.rpmShiftFlash) return "shift warn must be below shift flash";
  if (s.rpmShiftFlash > s.rpmBarMax) return "shift flash must not exceed RPM bar max";
  for (int i = 0; i < (int)Channel::COUNT; i++) {
    const LimitCfg &c = s.lim[i];
    if (!isfinite(c.warnLow) || !isfinite(c.warnHigh) || !isfinite(c.critLow) ||
        !isfinite(c.critHigh) || !isfinite(c.hysteresis) || c.hysteresis < 0)
      return "invalid limit value";
    if (!isOff(c.warnLow) && !isOff(c.critLow) && c.critLow > c.warnLow) return "critical low must be at or below warning low";
    if (!isOff(c.warnHigh) && !isOff(c.critHigh) && c.critHigh < c.warnHigh) return "critical high must be at or above warning high";
    if (!isOff(c.warnLow) && !isOff(c.warnHigh) && c.warnLow >= c.warnHigh) return "warning low must be below warning high";
  }
  if (s.injFlowCcMin < 50 || s.injFlowCcMin > 2000) return "injector flow must be 50-2000 cc/min";
  if (s.injDeadMs < 0 || s.injDeadMs > 3) return "injector opening time must be 0-3 ms";
  if (s.injBattCorr < 0 || s.injBattCorr > 1) return "battery correction must be 0-1 ms/V";
  if (s.injPulsesPerCycle < 0.5f || s.injPulsesPerCycle > 8) return "pulses per cycle must be 0.5-8";
  if (s.fuelCal < 0.5f || s.fuelCal > 2) return "calibration factor must be 0.5-2";
  if (s.tankL < 0 || s.tankL > 50) return "tank size must be 0-50 L";
  if (s.injBank1 < 1 || s.injBank1 > 4 || s.injBank2 < 0 || s.injBank2 > 4) return "injector counts out of range";
  if (s.driverHoldMs < 300 || s.driverHoldMs > 5000) return "driver hold must be 300-5000 ms";
  if (s.driverTimeoutS < 5 || s.driverTimeoutS > 120) return "driver auto-select must be 5-120 s";
  if (s.eggHoldMs < 500 || s.eggHoldMs > 5000) return "menu hold must be 500-5000 ms";
  if (s.secretHoldMs < 2000 || s.secretHoldMs > 15000 || s.secretHoldMs <= s.eggHoldMs)
    return "secret hold must be 2000-15000 ms and longer than the menu hold";
  if (s.sdRowMs < 20 || s.sdRowMs > 1000) return "log row interval must be 20-1000 ms";
  if (s.units < 0 || s.units > 1) return "units must be metric or US";
  return nullptr;
}

void settings_begin() {
  Settings s;
  settings_defaults(s);
  Preferences p;
  if (p.begin("settings", true)) {
    const uint16_t ver = p.getUShort("ver", 0);
    const size_t len = p.getBytesLength("blob");
    // Version 1 had no `units` field (the last one): load it and keep the default units.
    const size_t want = ver == 1 ? offsetof(Settings, units) : sizeof(Settings);
    if ((ver == 1 || ver == SETTINGS_VERSION) && len == want) {
      Settings stored = s;                     // defaults for anything the old layout lacks
      p.getBytes("blob", &stored, want);
      if (settings_validate(stored) == nullptr) s = stored;
      else Serial.println("[CFG] Stored settings invalid, using defaults");
      if (ver == 1) Serial.println("[CFG] Loaded version-1 settings; units set to the default");
    }
    p.end();
  }
  portENTER_CRITICAL(&s_mux);
  s_active = s;
  portEXIT_CRITICAL(&s_mux);
  apply(s_active);
}

const Settings &cfg() { return s_active; }

const char *settings_commit(const Settings &s) {
  if (const char *err = settings_validate(s)) return err;
  Preferences p;
  if (!p.begin("settings", false)) return "flash storage unavailable";
  const bool ok = p.putBytes("blob", &s, sizeof(s)) == sizeof(s) && p.putUShort("ver", SETTINGS_VERSION);
  p.end();
  if (!ok) return "flash write failed";
  portENTER_CRITICAL(&s_mux);
  s_active = s;
  portEXIT_CRITICAL(&s_mux);
  apply(s_active);
  s_generation = s_generation + 1;
  return nullptr;
}

uint32_t settings_generation() { return s_generation; }

int settings_driver_count() {
  int n = 0;
  for (int i = 0; i < MAX_DRIVERS; i++) if (s_active.drivers[i][0]) n++;
  return n;
}

const char *settings_driver(int i) {
  for (int k = 0; k < MAX_DRIVERS; k++) {
    if (!s_active.drivers[k][0]) continue;
    if (i-- == 0) return s_active.drivers[k];
  }
  return "Driver";
}
