// FUEL: fuel used / flow / injector duty, estimated from injector PW (see ecu/fuel.h).
// Uses the same 2x4 tile grid as the ENGINE page.
#include "ui/pages/pages.h"
#include "ui/widgets/tile.h"
#include "ui/widgets/text.h"
#include "ui/theme.h"
#include "ui/layout.h"
#include "board/display.h"
#include "ecu/fuel.h"
#include "config.h"
#include "settings/settings.h"
#include "settings/units.h"
#include <stdio.h>

namespace {
Tile t[8];
constexpr uint32_t VALUE_UPDATE_MS = 200;   // 5 Hz is plenty for totals and averages
uint32_t lastUpdate = 0;

void enter() {
  lastUpdate = 0;
  gfx->fillScreen(col::BG);
  txt::draw(19, 19, "FUEL", font_assets::LABEL, col::FG);
  // Settings the estimate is based on, so a wrong config is easy to spot.
  char info[96];
  snprintf(info, sizeof(info), "EST: %.0f CC/MIN  %dx%d INJ  %.2f MS OPEN  CAL x%.2f",
           (double)cfg().injFlowCcMin, (int)cfg().injBank1, (int)cfg().injBank2,
           (double)cfg().injDeadMs, (double)cfg().fuelCal);
  txt::right(781, 22, info, font_assets::SMALL, col::MUTED);
  // Units follow the laptop-app setting (metric or US); gallons need 2 decimals for flow.
  const NumberFormat ff = units::us() ? NumberFormat::DECIMAL_2 : NumberFormat::DECIMAL_1;
  t[0].init(layout::ENGINE_COOLANT, "FUEL USED", units::volUnit(), Channel::FUEL_USED, NumberFormat::DECIMAL_2);
  t[1].init(layout::ENGINE_INTAKE, "FLOW NOW", units::flowUnit(), Channel::FUEL_FLOW, ff);
  t[2].init(layout::ENGINE_BATTERY, "INJ DUTY", "%", Channel::INJ_DUTY);
  t[3].init(layout::ENGINE_BARO, "AVG FLOW", units::flowUnit(), Channel::FUEL_AVG, ff);
  t[4].init(layout::ENGINE_MAP, "FUEL LEFT", units::volUnit(), Channel::FUEL_LEFT, NumberFormat::DECIMAL_2);
  t[5].init(layout::ENGINE_AFR, "TIME LEFT", "MIN", Channel::FUEL_TIME);
  t[6].init(layout::ENGINE_ADVANCE, "RUN TIME", "MIN", Channel::RUN_TIME, NumberFormat::DECIMAL_1);
  t[7].init(layout::ENGINE_INJ_PW, "PEAK DUTY", "%", Channel::PEAK_DUTY);
  for (Tile &x : t) x.drawStatic();
}

void update(const EcuData &d, bool linked, uint32_t now) {
  if (lastUpdate && now - lastUpdate < VALUE_UPDATE_MS) return;
  lastUpdate = now;
  FuelStats f;
  fuel_get(f);
  const bool live = linked && f.valid;
  t[0].update(units::vol(f.usedL), d.everRx, now);                 // totals stay visible if the ECU drops out
  t[1].update(units::vol(f.flowLph), live, now);
  t[2].update(f.dutyPct, live, now);
  t[3].update(units::vol(f.avgLph), f.avgLph > 0, now);             // after 30 s of running
  t[4].update(units::vol(f.leftL), f.tankKnown, now);               // needs the tank size (laptop app, Fuel tab)
  t[5].update(f.minutesLeft, f.minutesLeft >= 0, now);
  t[6].update(f.runSec / 60.0f, d.everRx, now);
  t[7].update(f.peakDutyPct, d.everRx, now);
}
}  // namespace

const Page PAGE_FUEL = {"FUEL", enter, update};
