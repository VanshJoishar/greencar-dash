#include "ui/alarms.h"
#include <math.h>

namespace {
struct Runtime { AlertLevel state = AlertLevel::NORMAL; };
Runtime current[static_cast<int>(Channel::COUNT)];
Limits active[static_cast<int>(Channel::COUNT)] = {
  limits::RPM, limits::TPS, limits::MAP, limits::COOLANT, limits::AFR, limits::BATTERY, limits::INTAKE,
  limits::BARO, limits::ADVANCE, limits::INJ_PW, limits::FUEL_USED, limits::FUEL_FLOW, limits::FUEL_AVG,
  limits::INJ_DUTY, limits::FUEL_LEFT, limits::FUEL_TIME, limits::RUN_TIME, limits::PEAK_DUTY,
  limits::RX_RATE, limits::RX_TOTAL, limits::RX_ERRORS, limits::TX_ERRORS, limits::BUS_ERRORS,
  limits::MISSED, limits::UI_FPS, limits::FRAME_MS};
static bool crossedHigh(float v, float lim, float h, bool already) {
  return lim < limits::P && v >= lim - (already ? h : 0.0f);
}
static bool crossedLow(float v, float lim, float h, bool already) {
  return lim > limits::N && v <= lim + (already ? h : 0.0f);
}
static void set(Channel c, float v, bool valid) {
  const int i = static_cast<int>(c);
  Runtime &r = current[i];
  const Limits &l = active[i];
  if (!valid || !l.enabled || !isfinite(v)) { r.state = AlertLevel::NORMAL; return; }
  bool criticalWas = r.state == AlertLevel::CRITICAL;
  if (crossedHigh(v,l.critHigh,l.hysteresis,criticalWas) ||
      crossedLow(v,l.critLow,l.hysteresis,criticalWas)) {
    r.state = AlertLevel::CRITICAL; return;
  }
  bool warningWas = r.state != AlertLevel::NORMAL;
  if (crossedHigh(v,l.warnHigh,l.hysteresis,warningWas) ||
      crossedLow(v,l.warnLow,l.hysteresis,warningWas)) {
    r.state = AlertLevel::WARNING; return;
  }
  r.state = AlertLevel::NORMAL;
}
}
void alarms_update(const EcuData& d, bool linked, uint32_t now) {
  set(Channel::RPM,d.rpm,linked && ecu_channel_valid(d,Channel::RPM,now));
  set(Channel::TPS,d.tps,linked && ecu_channel_valid(d,Channel::TPS,now));
  set(Channel::MAP,d.map,linked && ecu_channel_valid(d,Channel::MAP,now));
  set(Channel::COOLANT,d.clt,linked && ecu_channel_valid(d,Channel::COOLANT,now));
  set(Channel::AFR,d.afr1,linked && ecu_channel_valid(d,Channel::AFR,now));
  set(Channel::BATTERY,d.batt,linked && ecu_channel_valid(d,Channel::BATTERY,now));
  set(Channel::INTAKE,d.mat,linked && ecu_channel_valid(d,Channel::INTAKE,now));
  set(Channel::BARO,d.baro,linked && ecu_channel_valid(d,Channel::BARO,now));
  set(Channel::ADVANCE,d.advance,linked && ecu_channel_valid(d,Channel::ADVANCE,now));
  set(Channel::INJ_PW,d.pw1,linked && ecu_channel_valid(d,Channel::INJ_PW,now));
}
void alarms_diag(Channel c, float value, bool valid) { set(c,value,valid); }
void alarms_set_limits(Channel c, const Limits &l) {
  if ((int)c < (int)Channel::COUNT) active[(int)c] = l;
}
void alarms_clear_diag() {
  for (int i=(int)Channel::RX_RATE;i<(int)Channel::COUNT;i++) current[i].state=AlertLevel::NORMAL;
}
AlertLevel alarms_get(Channel c) { return current[static_cast<int>(c)].state; }
AlertLevel alarms_worst() {
  AlertLevel worst=AlertLevel::NORMAL;
  for (const auto& c:current) if ((int)c.state>(int)worst) worst=c.state;
  return worst;
}
bool alarms_flash_on(uint32_t now) { return (now / limits::FLASH_HALF_PERIOD_MS) % 2 == 0; }
