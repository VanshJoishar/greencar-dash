#include "settings/config_link.h"
#include "settings/settings.h"
#include "settings/units.h"
#include "board/rtc.h"
#include "config.h"
#include "ecu/ecu_data.h"
#include "ui/driver_select.h"
#include <Arduino.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef FW_VERSION
#define FW_VERSION "2.3"
#endif

namespace {
// CHOICE: whole number; its options are sent in the unit field, separated by ';'.
enum class T : char { INT = 'I', FLT = 'F', OPT = 'O', BOOL = 'B', STR = 'S', CHOICE = 'C' };

struct Item {
  char key[28];
  T type;
  float lo, hi;
  size_t offset;      // into Settings
  float offValue;     // OPT: value meaning "off" (limits::N or limits::P)
  const char *group, *label, *unit, *help;
  units::Kind kind;   // converted to the display units for the laptop app
};

// Channels shown in the warning-limits table (RPM is set by the shift lights).
// lo/hi and units are metric; `kind` says how to convert them for display.
struct LimitRow { Channel ch; const char *id, *label, *unit; float lo, hi; units::Kind kind; };
const LimitRow LIMIT_ROWS[] = {
  {Channel::COOLANT, "COOLANT", "Coolant temp", "C", -40, 200, units::TEMP},
  {Channel::INTAKE, "INTAKE", "Intake air temp", "C", -40, 150, units::TEMP},
  {Channel::BATTERY, "BATTERY", "Battery voltage", "V", 0, 20, units::NONE},
  {Channel::AFR, "AFR", "Air/fuel ratio", "", 5, 25, units::NONE},
  {Channel::MAP, "MAP", "Manifold pressure", "kPa", 0, 400, units::PRESS},
  {Channel::TPS, "TPS", "Throttle position", "%", 0, 100, units::NONE},
  {Channel::ADVANCE, "ADVANCE", "Ignition advance", "deg", -20, 80, units::NONE},
  {Channel::INJ_PW, "INJ_PW", "Injector pulse width", "ms", 0, 50, units::NONE},
  {Channel::BARO, "BARO", "Barometric pressure", "kPa", 50, 120, units::PRESS},
  {Channel::INJ_DUTY, "INJ_DUTY", "Injector duty", "%", 0, 120, units::NONE},
  {Channel::FUEL_LEFT, "FUEL_LEFT", "Fuel left", "L", 0, 50, units::VOL},
  {Channel::FUEL_TIME, "FUEL_TIME", "Fuel time left", "min", 0, 600, units::NONE},
};

constexpr int MAX_ITEMS = 128;
Item items[MAX_ITEMS];
int itemCount = 0;
Settings edit;          // pending edit between $BEGIN and $SAVE
bool editing = false;

void add(const char *key, T type, float lo, float hi, size_t off, const char *group, const char *label,
         const char *unit, const char *help, float offValue = 0, units::Kind kind = units::NONE) {
  if (itemCount >= MAX_ITEMS) return;
  Item &it = items[itemCount++];
  strncpy(it.key, key, sizeof(it.key) - 1);
  it.type = type; it.lo = lo; it.hi = hi; it.offset = off; it.offValue = offValue;
  it.group = group; it.label = label; it.unit = unit; it.help = help; it.kind = kind;
}

// The laptop app sees values in the units the dash is set to now. This stays fixed for a
// whole edit (what was listed is what comes back), so switching units and editing other
// values in the same save is safe.
bool appUs() { return cfg().units != 0; }

// Display value rounded to 2 decimals, so 98 C shows as 208.4 F, not 208.399994.
float shown(units::Kind k, float metric) {
  const float v = units::toShown(k, metric, appUs());
  return k == units::NONE ? v : roundf(v * 100.0f) / 100.0f;
}

void buildItems() {
  static char driverKeys[MAX_DRIVERS][12];
  for (int i = 0; i < MAX_DRIVERS; i++) {
    snprintf(driverKeys[i], sizeof(driverKeys[i]), "driver.%d", i);
    add(driverKeys[i], T::STR, 0, DRIVER_NAME_LEN - 1, offsetof(Settings, drivers) + i * DRIVER_NAME_LEN,
        "Drivers", "Driver", "", "Shown in the boot menu in this order. Empty = unused.");
  }
  add("rpm.bar_max", T::INT, 3000, 20000, offsetof(Settings, rpmBarMax), "Shift lights", "RPM bar full scale", "rpm",
      "RPM at which the shift-light bar is completely lit.");
  add("rpm.shift_warn", T::INT, 1000, 20000, offsetof(Settings, rpmShiftWarn), "Shift lights", "Shift warning", "rpm",
      "Bar segments above this turn red; RPM number turns amber.");
  add("rpm.shift_flash", T::INT, 1000, 20000, offsetof(Settings, rpmShiftFlash), "Shift lights", "Shift now (flash)", "rpm",
      "Whole bar flashes: shift.");

  struct Field { const char *suffix, *label; size_t off; bool isLow; };
  const Field fields[] = {
    {"warn_low", "Warn low", offsetof(LimitCfg, warnLow), true},
    {"warn_high", "Warn high", offsetof(LimitCfg, warnHigh), false},
    {"crit_low", "Critical low", offsetof(LimitCfg, critLow), true},
    {"crit_high", "Critical high", offsetof(LimitCfg, critHigh), false},
  };
  static char limitKeys[sizeof(LIMIT_ROWS) / sizeof(LIMIT_ROWS[0])][6][28];
  int r = 0;
  for (const LimitRow &row : LIMIT_ROWS) {
    const size_t base = offsetof(Settings, lim) + (size_t)row.ch * sizeof(LimitCfg);
    snprintf(limitKeys[r][0], 28, "lim.%s.on", row.id);
    add(limitKeys[r][0], T::BOOL, 0, 1, base + offsetof(LimitCfg, enabled), "Warning limits", row.label, row.unit,
        "Off = this channel never shows a warning.", 0, row.kind);
    for (int f = 0; f < 4; f++) {
      snprintf(limitKeys[r][1 + f], 28, "lim.%s.%s", row.id, fields[f].suffix);
      add(limitKeys[r][1 + f], T::OPT, row.lo, row.hi, base + fields[f].off, "Warning limits", row.label, row.unit,
          fields[f].label, fields[f].isLow ? limits::N : limits::P, row.kind);
    }
    snprintf(limitKeys[r][5], 28, "lim.%s.hyst", row.id);
    add(limitKeys[r][5], T::FLT, 0, row.hi - row.lo, base + offsetof(LimitCfg, hysteresis), "Warning limits", row.label,
        row.unit, "Hysteresis: how far back it must come before the warning clears.", 0,
        row.kind == units::TEMP ? units::TEMP_DELTA : row.kind);
    r++;
  }

  add("fuel.inj_flow", T::FLT, 50, 2000, offsetof(Settings, injFlowCcMin), "Fuel", "Injector flow", "cc/min",
      "One injector's flow at your fuel pressure (lb/hr x 10.5).");
  add("fuel.inj_dead", T::FLT, 0, 3, offsetof(Settings, injDeadMs), "Fuel", "Injector opening time", "ms",
      "TunerStudio: Injector Open Time at 13.2 V.");
  add("fuel.batt_corr", T::FLT, 0, 1, offsetof(Settings, injBattCorr), "Fuel", "Battery voltage correction", "ms/V",
      "TunerStudio: battery voltage correction.");
  add("fuel.bank1", T::INT, 1, 4, offsetof(Settings, injBank1), "Fuel", "Injectors on INJ1", "", "");
  add("fuel.bank2", T::INT, 0, 4, offsetof(Settings, injBank2), "Fuel", "Injectors on INJ2", "", "0 if INJ2 is unused.");
  add("fuel.pulses", T::FLT, 0.5f, 8, offsetof(Settings, injPulsesPerCycle), "Fuel", "Firings per injector per cycle", "",
      "Sequential: 1. Simultaneous: squirts per cycle.");
  add("fuel.cal", T::FLT, 0.5f, 2, offsetof(Settings, fuelCal), "Fuel", "Calibration factor", "x",
      "Litres added at refill / litres the dash showed.");
  add("fuel.tank", T::FLT, 0, 50, offsetof(Settings, tankL), "Fuel", "Tank size", "L",
      "0 = unknown (FUEL LEFT and TIME LEFT show --).", 0, units::VOL);

  add("ctl.driver_hold", T::INT, 300, 5000, offsetof(Settings, driverHoldMs), "Controls", "Driver menu: hold to select", "ms", "");
  add("ctl.driver_timeout", T::INT, 5, 120, offsetof(Settings, driverTimeoutS), "Controls", "Driver menu: auto-select after", "s", "");
  add("ctl.egg_hold", T::INT, 500, 5000, offsetof(Settings, eggHoldMs), "Controls", "Hidden menu: hold to play/exit", "ms", "");
  add("ctl.secret_hold", T::INT, 2000, 15000, offsetof(Settings, secretHoldMs), "Controls", "Hidden menu: hold to open", "ms", "");
  add("disp.units", T::CHOICE, 0, 1, offsetof(Settings, units), "Display", "Units",
      "Metric (C, kPa, L);US (F, psi, gal)",
      "Units on the dash screen and in this app. Alarms and SD logs always stay metric.");
  add("log.row_ms", T::INT, 20, 1000, offsetof(Settings, sdRowMs), "Logging", "Data CSV row interval", "ms",
      "50 ms = 20 rows/s. The CAN CSV always logs every frame.");
}

const Item *find(const char *key) {
  for (int i = 0; i < itemCount; i++) if (strcmp(items[i].key, key) == 0) return &items[i];
  return nullptr;
}

void formatValue(const Item &it, const Settings &s, char *out, size_t len) {
  const uint8_t *p = (const uint8_t *)&s + it.offset;
  float f;
  int32_t i;
  switch (it.type) {
    case T::INT: case T::CHOICE: memcpy(&i, p, 4); snprintf(out, len, "%ld", (long)i); break;
    case T::BOOL: snprintf(out, len, "%d", *p ? 1 : 0); break;
    case T::STR: snprintf(out, len, "%s", (const char *)p); break;
    case T::FLT: memcpy(&f, p, 4); snprintf(out, len, "%g", (double)shown(it.kind, f)); break;
    case T::OPT:
      memcpy(&f, p, 4);
      if (f <= limits::N || f >= limits::P) snprintf(out, len, "off");
      else snprintf(out, len, "%g", (double)shown(it.kind, f));
      break;
  }
}

// Returns nullptr on success, else the reason.
const char *parseValue(const Item &it, const char *v, Settings &s) {
  uint8_t *p = (uint8_t *)&s + it.offset;
  char *end = nullptr;
  switch (it.type) {
    case T::STR: {
      const size_t n = strlen(v);
      if (n > (size_t)it.hi) return "too long";
      memset(p, 0, (size_t)it.hi + 1);
      memcpy(p, v, n);
      return nullptr;
    }
    case T::BOOL:
      if (strcmp(v, "0") && strcmp(v, "1")) return "must be 0 or 1";
      *p = v[0] == '1';
      return nullptr;
    case T::CHOICE:
    case T::INT: {
      const long i = strtol(v, &end, 10);
      if (end == v || *end) return "not a whole number";
      if (i < it.lo || i > it.hi) return "out of range";
      const int32_t i32 = (int32_t)i;
      memcpy(p, &i32, 4);
      return nullptr;
    }
    case T::OPT:
      if (strcmp(v, "off") == 0 || *v == 0) { memcpy(p, &it.offValue, 4); return nullptr; }
      // fall through
    case T::FLT: {
      // Sent back unchanged: keep the stored metric value exactly (no rounding drift).
      char current[32];
      formatValue(it, s, current, sizeof(current));
      if (strcmp(v, current) == 0) return nullptr;
      float f = strtof(v, &end);
      if (end == v || *end || !isfinite(f)) return "not a number";
      f = units::fromShown(it.kind, f, appUs());
      const float tol = 0.001f * (fabsf(it.hi - it.lo) + 1.0f);   // rounding at the range ends
      if (f < it.lo - tol || f > it.hi + tol) return "out of range";
      if (f < it.lo) f = it.lo;
      if (f > it.hi) f = it.hi;
      memcpy(p, &f, 4);
      return nullptr;
    }
  }
  return "bad type";
}

void list(const Settings &s, Print &out) {
  char val[32];
  for (int i = 0; i < itemCount; i++) {
    const Item &it = items[i];
    formatValue(it, s, val, sizeof(val));
    // Range in display units (hysteresis is a difference, so its 0 stays 0).
    const float lo = shown(it.kind, it.lo), hi = shown(it.kind, it.hi);
    out.printf("$ITEM %s|%c|%g|%g|%s|%s|%s|%s|%s\n", it.key, (char)it.type, (double)lo, (double)hi, val,
                  it.group, it.label, units::appLabel(it.kind, appUs(), it.unit), it.help);
  }
  out.printf("$END %d\n", itemCount);
}

bool engineRunning() {
  EcuData d;
  ecu_snapshot(d);
  const uint32_t now = millis();
  return ecu_linked(d, now) && ecu_channel_valid(d, Channel::RPM, now) && d.rpm >= SECRET_MAX_RPM;
}

void handle(char *line, Print &out) {
  char *arg = strchr(line, ' ');
  if (arg) *arg++ = 0;
  else arg = line + strlen(line);

  if (!strcmp(line, "$HELLO")) {
    out.printf("$HELLO GreenCarDash|%s|%s %s|sim=%d\n", FW_VERSION, __DATE__, __TIME__, USE_SIM_DATA);
  } else if (!strcmp(line, "$STATUS")) {
    EcuData d;
    ecu_snapshot(d);
    const uint32_t now = millis();
    const bool linked = ecu_linked(d, now);
    out.printf("$STATUS linked=%d rpm=%d running=%d driver=%s\n", linked ? 1 : 0,
                  linked ? (int)d.rpm : 0, engineRunning() ? 1 : 0,
                  driver_select_active() ? "(choosing)" : driver_name());
  } else if (!strcmp(line, "$LIST")) {
    list(cfg(), out);
  } else if (!strcmp(line, "$LISTDEFAULTS")) {
    Settings d;
    settings_defaults(d);
    list(d, out);
  } else if (!strcmp(line, "$BEGIN")) {
    edit = cfg();
    editing = true;
    out.println("$OK BEGIN");
  } else if (!strcmp(line, "$SET")) {
    char *val = strchr(arg, ' ');
    if (val) *val++ = 0;
    else val = arg + strlen(arg);
    const Item *it = find(arg);
    const char *err = !editing ? "send $BEGIN first" : !it ? "unknown setting" : parseValue(*it, val, edit);
    if (err) out.printf("$ERR SET %s: %s\n", arg, err);
    else out.printf("$OK %s\n", arg);
  } else if (!strcmp(line, "$SAVE")) {
    const char *err = !editing ? "send $BEGIN first"
                      : engineRunning() ? "engine is running - stop it to change settings"
                                        : settings_commit(edit);
    if (err) out.printf("$ERR SAVE %s\n", err);
    else { editing = false; out.println("$OK SAVED"); Serial.println("[CFG] Settings saved from laptop"); }
  } else if (!strcmp(line, "$TIME") || !strcmp(line, "T")) {
    int Y, M, D, h, m, s;
    if (sscanf(arg, "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &s) == 6) {
      struct tm t{};
      t.tm_year = Y - 1900; t.tm_mon = M - 1; t.tm_mday = D;
      t.tm_hour = h; t.tm_min = m; t.tm_sec = s;
      const bool ok = rtc_set(t);
      out.println(ok ? "$OK TIME" : "$ERR clock not responding");
      Serial.println(ok ? "[RTC] Time set" : "[RTC] Failed to set time");
    } else {
      out.println("$ERR time format: YYYY-MM-DD HH:MM:SS");
    }
  } else if (line[0] == '$') {
    out.printf("$ERR unknown command %s\n", line);
  }
}
}  // namespace

void config_link_handle(char *line, Print &out) {
  static bool built = false;
  if (!built) { buildItems(); built = true; }
  handle(line, out);
}

void config_link_poll() {
  static char line[96];
  static uint8_t n = 0;
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c != '\n' && c != '\r') {
      if (n < sizeof(line) - 1) line[n++] = c;
      continue;
    }
    line[n] = 0;
    n = 0;
    if (line[0]) config_link_handle(line, Serial);
  }
}
