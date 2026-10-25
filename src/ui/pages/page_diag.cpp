// DIAG: status, counters with their own alert limits, and recent CAN frames.
#include "ui/pages/pages.h"
#include "board/display.h"
#include "ecu/can_link.h"
#include "ui/ui.h"
#include "ui/theme.h"
#include "ui/layout.h"
#include "ui/widgets/text.h"
#include "ui/widgets/tile.h"
#include "ui/alarms.h"
#include "config.h"
#include <stdio.h>

namespace {
Tile rxRate,rxTotal,rxErr,txErr,busErr,missed,fps,frameMs;
// Counters refresh at 5 Hz and the frame list at 2 Hz: readable, and light on PSRAM.
constexpr uint32_t TILE_UPDATE_MS = 200;
constexpr uint32_t LIST_UPDATE_MS = 500;
uint32_t lastDraw=0,lastTiles=0;
bool previousLinked=false;
uint8_t previousState=0xFF;
void drawHeader(bool linked,const CanStats& st){
 gfx->fillRect(16,60,768,38,col::BG);
 txt::draw(19,62,linked?"ECU ONLINE":"NO ECU DATA",font_assets::LABEL,linked?col::STATUS_GREEN:col::RED_EDGE);
 const char* states[]={"STOPPED","RUNNING","BUS-OFF","RECOVER"};
 const char* state=st.started ? (st.state<4?states[st.state]:"UNKNOWN") : "NO CAN";
 txt::right(781,62,state,font_assets::LABEL,st.state==2?col::RED_EDGE:col::MUTED);
 display_mark_dirty();
}
void enter(){
 gfx->fillScreen(col::BG);
 txt::draw(19,17,"CAN DIAGNOSTICS",font_assets::LABEL,col::FG);
 char settings[42];snprintf(settings,sizeof(settings),"%dK / BASE %d",CAN_BITRATE_KBPS,MS_BASE_ID);
 txt::right(781,18,settings,font_assets::SMALL,col::MUTED);
 rxRate.init(layout::DIAG_RX_RATE,"RX RATE","/S",Channel::RX_RATE,NumberFormat::INTEGER,true);
 rxTotal.init(layout::DIAG_RX_TOTAL,"RX TOTAL","",Channel::RX_TOTAL,NumberFormat::COMPACT,true);
 rxErr.init(layout::DIAG_RX_ERRORS,"RX ERR","",Channel::RX_ERRORS,NumberFormat::INTEGER,true);
 txErr.init(layout::DIAG_TX_ERRORS,"TX ERR","",Channel::TX_ERRORS,NumberFormat::INTEGER,true);
 busErr.init(layout::DIAG_BUS_ERRORS,"BUS ERR","",Channel::BUS_ERRORS,NumberFormat::INTEGER,true);
 missed.init(layout::DIAG_MISSED,"MISSED","",Channel::MISSED,NumberFormat::INTEGER,true);
 fps.init(layout::DIAG_UI_FPS,"UI FPS","",Channel::UI_FPS,NumberFormat::INTEGER,true);
 frameMs.init(layout::DIAG_FRAME_MS,"FRAME","MS",Channel::FRAME_MS,NumberFormat::INTEGER,true);
 Tile* t[]={&rxRate,&rxTotal,&rxErr,&txErr,&busErr,&missed,&fps,&frameMs};for(Tile*x:t)x->drawStatic();
 gfx->drawFastHLine(16,282,768,col::PANEL_EDGE);
 txt::draw(20,283,"CAN ID",font_assets::SMALL,col::MUTED);
 txt::draw(155,283,"AGE",font_assets::SMALL,col::MUTED);
 txt::draw(274,283,"COUNT",font_assets::SMALL,col::MUTED);
 txt::draw(442,283,"DATA BYTES",font_assets::SMALL,col::MUTED);
 lastDraw=0;lastTiles=0;previousState=0xFF;previousLinked=false;
 display_mark_dirty();
}
void update(const EcuData&,bool linked,uint32_t now){
 CanStats s{};can_get_stats(s);
 if(previousLinked!=linked || previousState!=s.state){
   drawHeader(linked,s);previousLinked=linked;previousState=s.state;
 }
 if (lastTiles && now-lastTiles<TILE_UPDATE_MS) return;
 lastTiles=now;
 bool valid=s.started;
 rxRate.update(s.rxPerSec,valid,now);rxTotal.update(s.rxTotal,valid,now);
 rxErr.update(s.rxErrCnt,valid,now);txErr.update(s.txErrCnt,valid,now);
 busErr.update(s.busErrors,valid,now);missed.update(s.rxMissed,valid,now);
 fps.update(g_uiStats.fps,true,now);frameMs.update(g_uiStats.frameMs,true,now);
 if (lastDraw && now-lastDraw<LIST_UPDATE_MS) return;
 lastDraw=now;
 CanFrameInfo recent[7];int n=can_get_recent(recent,7);
 char b[120];
 // Each row is composed off-screen and copied in one pass (no big clear = no flicker).
 for(int i=0;i<7;i++){
   const int y=305+i*19;
   if(!txt::canvasBegin(768,19,col::BG)) break;
   if(i<n){
     snprintf(b,sizeof(b),"%lu",(unsigned long)recent[i].id);
     txt::canvasText(20-16,0,b,font_assets::SMALL,col::FG);
     int32_t age=(int32_t)(now-recent[i].lastMs);
     snprintf(b,sizeof(b),"%ld",(long)(age<0?0:age));
     txt::canvasText(155-16,0,b,font_assets::SMALL,col::MUTED);
     snprintf(b,sizeof(b),"%lu",(unsigned long)recent[i].count);
     txt::canvasText(274-16,0,b,font_assets::SMALL,col::MUTED);
     b[0]=0;
     int offset=0;
     for(int j=0;j<recent[i].dlc && j<8;j++){
       offset+=snprintf(b+offset,sizeof(b)-offset,"%02X ",recent[i].data[j]);
       if(offset>=(int)sizeof(b)-4)break;
     }
     txt::canvasText(442-16,0,b,font_assets::SMALL,col::FG);
   }
   txt::canvasBlit(16,y);
 }
 display_mark_dirty();
}
}
const Page PAGE_DIAG={"DIAG",enter,update};
