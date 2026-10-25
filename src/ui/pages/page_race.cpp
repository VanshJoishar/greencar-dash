// RACE: glanceable at speed. RPM is visually dominant; critical tiles flash red.
#include "settings/settings.h"
#include "settings/units.h"
#include "ui/pages/pages.h"
#include "ui/widgets/rpm_bar.h"
#include "ui/widgets/text.h"
#include "ui/widgets/tile.h"
#include "ui/layout.h"
#include "ui/theme.h"
#include "ui/alarms.h"
#include "board/display.h"
#include "config.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {
RpmBar shift;
Tile tps,map,clt,afr,batt,mat;
// Big RPM number refreshes at 10 Hz; the shift bar keeps the full 20 FPS.
constexpr uint32_t RPM_UPDATE_MS = 100;
// Small tiles refresh at 10 Hz too: readable, and light on PSRAM bandwidth.
constexpr uint32_t TILE_UPDATE_MS = 100;
uint32_t lastRpmUpdateMs = 0, lastTileUpdateMs = 0;

// The RPM number sits in fixed-width, right-aligned digit cells (tabular figures).
// Only cells whose digit or colour changed are redrawn, each composed off-screen
// and copied once, so there is no visible "clear then draw" and the number never
// slides sideways when its width changes.
constexpr int RPM_CELLS = 5;     // up to 99999
constexpr int RPM_CELL_W = 86;   // widest HERO digit is 84 px; 86x153 fits the canvas
constexpr int RPM_X = 19;
constexpr int RPM_Y = 96;
char cellChar[RPM_CELLS];        // what each cell shows now (0 = must redraw)
uint16_t cellColor[RPM_CELLS];
uint16_t prevColor = 0xFFFF;

void resetRpmCells() {
  for (int i = 0; i < RPM_CELLS; i++) { cellChar[i] = 0; cellColor[i] = 0xFFFF; }
  prevColor = 0xFFFF;
}

void drawRpmNumber(const char* value, uint16_t color) {
  const font_assets::Font& font = font_assets::HERO;
  int n = (int)strlen(value);
  if (n > RPM_CELLS) { value += n - RPM_CELLS; n = RPM_CELLS; }
  for (int i = 0; i < RPM_CELLS; i++) {
    const char c = i >= RPM_CELLS - n ? value[i - (RPM_CELLS - n)] : ' ';
    if (c == cellChar[i] && color == cellColor[i]) continue;
    if (!txt::canvasBegin(RPM_CELL_W, font.height, col::BG)) return;
    if (c != ' ') {
      const char s[2] = {c, 0};
      txt::canvasText((RPM_CELL_W - txt::width(s, font)) / 2, 0, s, font, color);
    }
    txt::canvasBlit(RPM_X + i * RPM_CELL_W, RPM_Y);
    cellChar[i] = c;
    cellColor[i] = color;
  }
  prevColor = color;
}
void enter(){
 gfx->fillScreen(col::BG);
 txt::draw(19,62,"RPM",font_assets::LABEL,col::MUTED);
 shift.init(18,20,764,32,32,(float)cfg().rpmBarMax);shift.drawStatic();
 tps.init(layout::RACE_TPS,"THROTTLE","%",Channel::TPS,NumberFormat::INTEGER,true);
 // Units follow the laptop-app setting (metric or US); see settings/units.h.
 map.init(layout::RACE_MAP,"MANIFOLD",units::pressUnit(),Channel::MAP,
          units::us()?NumberFormat::DECIMAL_1:NumberFormat::INTEGER,true);
 clt.init(layout::RACE_COOLANT,"COOLANT",units::tempUnit(),Channel::COOLANT);
 afr.init(layout::RACE_AFR,"AFR","",Channel::AFR,NumberFormat::DECIMAL_1);
 batt.init(layout::RACE_BATTERY,"BATTERY","V",Channel::BATTERY,NumberFormat::DECIMAL_1);
 mat.init(layout::RACE_INTAKE,"INTAKE",units::tempUnit(),Channel::INTAKE);
 Tile* a[]={&tps,&map,&clt,&afr,&batt,&mat};for(Tile*t:a)t->drawStatic();
 resetRpmCells();lastRpmUpdateMs=0;lastTileUpdateMs=0;
 display_mark_dirty();
}
void update(const EcuData& d,bool linked,uint32_t now){
 bool rpmValid=linked && ecu_channel_valid(d,Channel::RPM,now);
 shift.update(d.rpm,rpmValid,now);
 const float shown=roundf(d.rpm/RPM_DISPLAY_STEP)*RPM_DISPLAY_STEP;
 char val[16]; if(!rpmValid)snprintf(val,sizeof(val),"--");
 else snprintf(val,sizeof(val),"%.0f",(double)shown);
 AlertLevel a=rpmValid?alarms_get(Channel::RPM):AlertLevel::NORMAL;
 uint16_t c=(a==AlertLevel::CRITICAL && alarms_flash_on(now))?col::RED_EDGE:
           (a==AlertLevel::WARNING?col::AMBER_EDGE:col::FG);
 // Urgent refresh on lost RPM validity, alert-color change, or first entry.
 const bool urgent = !rpmValid || c != prevColor || lastRpmUpdateMs == 0;
 if (urgent || now - lastRpmUpdateMs >= RPM_UPDATE_MS) {
   drawRpmNumber(val, c);
   lastRpmUpdateMs = now;
 }
 if (lastTileUpdateMs && now - lastTileUpdateMs < TILE_UPDATE_MS) return;
 lastTileUpdateMs = now;
 tps.update(d.tps,linked && ecu_channel_valid(d,Channel::TPS,now),now);map.update(units::press(d.map),linked && ecu_channel_valid(d,Channel::MAP,now),now);
 clt.update(units::temp(d.clt),linked && ecu_channel_valid(d,Channel::COOLANT,now),now);afr.update(d.afr1,linked && ecu_channel_valid(d,Channel::AFR,now),now);
 batt.update(d.batt,linked && ecu_channel_valid(d,Channel::BATTERY,now),now);mat.update(units::temp(d.mat),linked && ecu_channel_valid(d,Channel::INTAKE,now),now);
}
}
const Page PAGE_RACE={"RACE",enter,update};
