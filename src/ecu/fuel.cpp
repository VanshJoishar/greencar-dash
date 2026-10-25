#include "ecu/fuel.h"
#include "config.h"
#include "settings/settings.h"
#include <Arduino.h>

namespace {
constexpr uint32_t FRESH_MS = 500;      // RPM/PW older than this: don't integrate
constexpr uint32_t MAX_STEP_MS = 250;   // longer gaps are not counted (data dropout)
constexpr float RUNNING_RPM = 100.0f;
constexpr float MIN_RUN_FOR_AVG_S = 30.0f;   // average needs some running time to mean anything

portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
FuelStats s_stats = {};
uint32_t s_lastMs = 0;

// RPM arrives in frame 1512 (group 0), pulse widths in 1513 (group 1).
bool fresh(const EcuData &d, int group, uint32_t now) {
  return (d.groupMask & (1u << group)) && ecu_age_ms(now, d.groupLastMs[group]) < FRESH_MS;
}

// cc per second for one bank; also returns that bank's duty cycle (%).
// The ECU's reported PW includes the opening time, so duty uses the full PW
// and flow uses PW minus opening time.
float bankFlow(float pwMs, int injectors, float pulsesPerSec, float deadMs, float flowCcMin, float &dutyPct) {
  dutyPct = 0;
  if (injectors <= 0 || pwMs <= 0) return 0.0f;
  dutyPct = pwMs / 1000.0f * pulsesPerSec * 100.0f;
  float effMs = pwMs - deadMs;
  if (effMs < 0) effMs = 0;
  return injectors * (effMs / 1000.0f) * pulsesPerSec * (flowCcMin / 60.0f);
}
}  // namespace

void fuel_update(const EcuData &d, uint32_t now) {
  const bool valid = fresh(d, 0, now) && fresh(d, 1, now);
  const uint32_t step = s_lastMs ? ecu_age_ms(now, s_lastMs) : 0;
  s_lastMs = now;

  const Settings &c = cfg();
  float ccPerSec = 0, duty = 0;
  const bool running = valid && d.rpm >= RUNNING_RPM;
  if (running) {
    // Firings per injector per second: RPM/120 engine cycles/s (4-stroke) x pulses per cycle.
    const float pps = d.rpm / 120.0f * c.injPulsesPerCycle;
    // Some setups report PW2 = 0 when both banks fire together; use PW1 then.
    const float pw2 = d.pw2 > 0 ? d.pw2 : d.pw1;
    // Opening time grows as battery voltage drops (same correction as the ECU).
    float deadMs = c.injDeadMs;
    if (fresh(d, 3, now) && d.batt > 8.0f) deadMs += (13.2f - d.batt) * c.injBattCorr;
    if (deadMs < 0) deadMs = 0;
    float duty1 = 0, duty2 = 0;
    ccPerSec = (bankFlow(d.pw1, c.injBank1, pps, deadMs, c.injFlowCcMin, duty1) +
                bankFlow(pw2, c.injBank2, pps, deadMs, c.injFlowCcMin, duty2)) * c.fuelCal;
    duty = duty1 > duty2 ? duty1 : duty2;
  }
  const float lph = ccPerSec * 3.6f;     // cc/s -> L/h

  portENTER_CRITICAL(&s_mux);
  FuelStats &s = s_stats;
  s.valid = valid;
  if (step > 0 && step <= MAX_STEP_MS) {
    s.usedL += ccPerSec * step / 1.0e6f;   // cc/s x ms -> L
    if (running) s.runSec += step / 1000.0f;
  }
  s.flowLph = running ? s.flowLph + 0.2f * (lph - s.flowLph) : 0.0f;   // smoothed live value
  s.dutyPct = duty;
  if (duty > s.peakDutyPct) s.peakDutyPct = duty;
  s.avgLph = s.runSec >= MIN_RUN_FOR_AVG_S ? s.usedL / (s.runSec / 3600.0f) : 0.0f;
  s.tankKnown = c.tankL > 0;
  s.leftL = s.tankKnown ? max(0.0f, c.tankL - s.usedL) : 0.0f;
  s.minutesLeft = (s.tankKnown && s.avgLph > 0.1f) ? s.leftL / s.avgLph * 60.0f : -1.0f;
  portEXIT_CRITICAL(&s_mux);
}

void fuel_get(FuelStats &out) {
  portENTER_CRITICAL(&s_mux);
  out = s_stats;
  portEXIT_CRITICAL(&s_mux);
}
