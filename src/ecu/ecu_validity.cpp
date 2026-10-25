#include "ecu_data.h"
#include "config.h"
#include <math.h>

void ecu_mark_group(EcuData& d, uint8_t group, uint32_t nowMs) {
  if (group >= 5) return;
  d.groupMask |= (uint8_t)(1U << group);
  d.groupLastMs[group] = nowMs;
  d.lastRxMs = nowMs;
  d.everRx = true;
}

bool ecu_channel_valid(const EcuData& d, Channel c, uint32_t nowMs) {
  int group = -1;
  switch(c) {
    case Channel::RPM: case Channel::MAP: case Channel::COOLANT: case Channel::TPS: group=0; break;
    case Channel::INTAKE: case Channel::ADVANCE: case Channel::INJ_PW: group=1; break;
    case Channel::AFR: group=2; break;
    case Channel::BATTERY: group=3; break;
    default: return false; // BARO not available in simplified broadcast
  }
  if (!(d.groupMask & (1U << group))) return false;
  if (ecu_age_ms(nowMs, d.groupLastMs[group]) >= ECU_TIMEOUT_MS) return false;
  float value=0;
  switch(c) {
    case Channel::RPM: value=d.rpm; break;
    case Channel::MAP: value=d.map; break;
    case Channel::COOLANT: value=d.clt; break;
    case Channel::TPS: value=d.tps; break;
    case Channel::INTAKE: value=d.mat; break;
    case Channel::ADVANCE: value=d.advance; break;
    case Channel::INJ_PW: value=d.pw1; break;
    case Channel::AFR: value=d.afr1; break;
    case Channel::BATTERY: value=d.batt; break;
    default: return false;
  }
  return isfinite(value);
}
