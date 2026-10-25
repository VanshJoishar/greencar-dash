// ENGINE: all 8 channels with identical, readable tiles and independent limits.
#include "ui/pages/pages.h"
#include "ui/widgets/tile.h"
#include "ui/widgets/text.h"
#include "ui/theme.h"
#include "ui/layout.h"
#include "board/display.h"
#include "settings/units.h"

namespace {
Tile t[8];
// Values refresh at 10 Hz: easy to read, and keeps PSRAM traffic low so the panel doesn't shift.
constexpr uint32_t VALUE_UPDATE_MS = 100;
uint32_t lastUpdate = 0;
void enter(){
 lastUpdate=0;
 gfx->fillScreen(col::BG);
 txt::draw(19,19,"ENGINE DATA",font_assets::LABEL,col::FG);
 // Units follow the laptop-app setting (metric or US); see settings/units.h.
 const NumberFormat pf=units::us()?NumberFormat::DECIMAL_1:NumberFormat::INTEGER;
 t[0].init(layout::ENGINE_COOLANT,"COOLANT",units::tempUnit(),Channel::COOLANT);
 t[1].init(layout::ENGINE_INTAKE,"INTAKE",units::tempUnit(),Channel::INTAKE);
 t[2].init(layout::ENGINE_BATTERY,"BATTERY","V",Channel::BATTERY,NumberFormat::DECIMAL_1);
 t[3].init(layout::ENGINE_BARO,"BARO",units::pressUnit(),Channel::BARO,pf);
 t[4].init(layout::ENGINE_MAP,"MANIFOLD",units::pressUnit(),Channel::MAP,pf);
 t[5].init(layout::ENGINE_AFR,"AFR","",Channel::AFR,NumberFormat::DECIMAL_1);
 t[6].init(layout::ENGINE_ADVANCE,"IGNITION","DEG",Channel::ADVANCE,NumberFormat::DECIMAL_1);
 t[7].init(layout::ENGINE_INJ_PW,"INJ PW","MS",Channel::INJ_PW,NumberFormat::DECIMAL_1);
 for(Tile& x:t)x.drawStatic();
}
void update(const EcuData& d,bool linked,uint32_t now){
 if (lastUpdate && now-lastUpdate<VALUE_UPDATE_MS) return;
 lastUpdate=now;
 t[0].update(units::temp(d.clt),linked && ecu_channel_valid(d,Channel::COOLANT,now),now);t[1].update(units::temp(d.mat),linked && ecu_channel_valid(d,Channel::INTAKE,now),now);
 t[2].update(d.batt,linked && ecu_channel_valid(d,Channel::BATTERY,now),now);t[3].update(units::press(d.baro),linked && ecu_channel_valid(d,Channel::BARO,now),now);
 t[4].update(units::press(d.map),linked && ecu_channel_valid(d,Channel::MAP,now),now);t[5].update(d.afr1,linked && ecu_channel_valid(d,Channel::AFR,now),now);
 t[6].update(d.advance,linked && ecu_channel_valid(d,Channel::ADVANCE,now),now);t[7].update(d.pw1,linked && ecu_channel_valid(d,Channel::INJ_PW,now),now);
}
}
const Page PAGE_ENGINE={"ENGINE",enter,update};
