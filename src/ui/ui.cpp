// Page manager, tap navigation, centralized alarms, status banner, frame pacing.
#include "ui/ui.h"
#include "board/display.h"
#include "board/touch.h"
#include "config.h"
#include "ecu/ecu_data.h"
#include "ecu/can_link.h"
#include "ui/alarms.h"
#include "ui/pages/pages.h"
#include "ui/widgets/text.h"
#include "ui/theme.h"
#include "ui/boot_logo.h"
#include "board/page_button.h"
#include "ui/easter_eggs.h"
#include "logging/sd_logger.h"
#include "ui/driver_select.h"
#include "ecu/fuel.h"
#include "settings/settings.h"

UiStats g_uiStats;
static int page=0;
static uint32_t lastFrame=0,lastDiag=0;
static bool lastLinked=false, footerFirst=true;
static AlertLevel lastAlert=AlertLevel::NORMAL;
static bool lastFlash=false;
static void statusStatic(){
 gfx->drawFastHLine(16,444,768,col::PANEL_EDGE);
 // Page dots, centred on the screen for any number of pages (22 px apart).
 const int dotX0=400-(PAGE_COUNT-1)*11;
 for(int i=0;i<PAGE_COUNT;i++)gfx->fillCircle(dotX0+i*22,462,5,i==page?col::FG:col::PANEL_EDGE);
 txt::right(782,448,PAGES[page]->name,font_assets::SMALL,col::MUTED);
 footerFirst=true;
 display_mark_dirty();
}
static void statusUpdate(bool linked,uint32_t now){
 AlertLevel worst=alarms_worst();
 bool phase=alarms_flash_on(now);
 if(!footerFirst && linked==lastLinked && worst==lastAlert && (worst!=AlertLevel::CRITICAL || phase==lastFlash))return;
 lastLinked=linked;lastAlert=worst;lastFlash=phase;footerFirst=false;
 gfx->fillRect(16,448,343,30,col::BG);
 uint16_t dot=linked?col::STATUS_GREEN:col::RED_EDGE;
 gfx->fillCircle(27,462,6,dot);
 txt::draw(43,448,linked?"ECU ONLINE":"NO ECU DATA",font_assets::SMALL,linked?col::MUTED:col::RED_EDGE);
 if(worst!=AlertLevel::NORMAL){
   const char *label=worst==AlertLevel::CRITICAL?"CRITICAL ALERT":"WARNING";
   uint16_t c=worst==AlertLevel::CRITICAL?(phase?col::RED_EDGE:col::MUTED):col::AMBER_EDGE;
   txt::draw(200,448,label,font_assets::SMALL,c);
 }
 display_mark_dirty();
}
// SD logging indicator in the footer, between the page dots (x ~360-440) and the page name.
static void sdStatusUpdate(){
 static SdState last=SdState::OFF;
 static bool first=true;
 const SdState st=sd_logger_state();
 if(!first && st==last && !footerFirst) return;
 first=false; last=st;
 constexpr int X=480;   // keep clear of the page dots
 gfx->fillRect(X-4,448,130,30,col::BG);
 switch(st){
   case SdState::LOGGING: gfx->fillCircle(X+6,462,6,col::RED_EDGE); txt::draw(X+18,448,"SD REC",font_assets::SMALL,col::MUTED); break;
   case SdState::READY:   txt::draw(X,448,"SD READY",font_assets::SMALL,col::SOFT); break;
   case SdState::ERROR:   txt::draw(X,448,"SD ERROR",font_assets::SMALL,col::AMBER_EDGE); break;
   case SdState::NOT_RECORDING: txt::draw(X,448,"SD OFF",font_assets::SMALL,col::SOFT); break;
   default: break;   // no card: show nothing
 }
 display_mark_dirty();
}
// True if any engine channel (not CAN/UI diagnostics) is in a critical alarm.
static bool engineCritical(){
 for(int c=(int)Channel::RPM;c<=(int)Channel::INJ_PW;c++)
   if(alarms_get((Channel)c)==AlertLevel::CRITICAL)return true;
 return false;
}
static void enterPage(int index){
 page=(index+PAGE_COUNT)%PAGE_COUNT;
 PAGES[page]->enter();statusStatic();
}
void ui_begin(){
  // SAE logo with black background. No white panel or animation.
  boot_logo_show(3000);
  driver_select_begin(millis());   // who's driving? -> then the dash (see ui_update)
}
void ui_update(){
 uint32_t now=millis();if(now-lastFrame<UI_FRAME_MS)return;
 lastFrame=now;
 const uint32_t frameStart=now;
  int16_t tx, ty;
  const bool tapped = touch_tap(tx, ty);
  // Long press: 1 s in driver select, 1.5 s in the easter-egg menu, 5 s (hidden) on the dash.
  const ButtonEvent btn = page_button_poll((uint32_t)(driver_select_active() ? cfg().driverHoldMs
                                         : eggs_active() ? cfg().eggHoldMs : cfg().secretHoldMs));
 EcuData d;ecu_snapshot(d);
 // Read the clock again AFTER the snapshot so it is never older than the data
 // (touch/button I2C above can take a few ms while CAN frames keep arriving).
 now=millis();
 bool linked=ecu_linked(d,now);
 #if !USE_SIM_DATA
  static bool previousLinked = false;

  if (linked != previousLinked) {
      previousLinked = linked;

      CanStats st{};
      can_get_stats(st);

      Serial.printf(
          "[CAN] ECU=%s | Last frame age=%lu ms | "
          "RX/s=%lu | RX Total=%lu | "
          "Missed=%lu | Bus Errors=%lu | State=%u\n",
          linked ? "ONLINE" : "NO DATA",
          (unsigned long)(d.everRx ? ecu_age_ms(now, d.lastRxMs) : 0),
          (unsigned long)st.rxPerSec,
          (unsigned long)st.rxTotal,
          (unsigned long)st.rxMissed,
          (unsigned long)st.busErrors,
          (unsigned)st.state
      );
  }
  #endif
 alarms_update(d,linked,now);
 {
   FuelStats fs; fuel_get(fs);
   alarms_diag(Channel::INJ_DUTY,fs.dutyPct,linked && fs.valid);
   alarms_diag(Channel::FUEL_LEFT,fs.leftL,fs.tankKnown);
   alarms_diag(Channel::FUEL_TIME,fs.minutesLeft,fs.minutesLeft>=0);
 }
 // Always evaluate diagnostics, even when another page is selected, so warnings persist.
 if(now-lastDiag>=250){
   lastDiag=now;
#if !USE_SIM_DATA
   CanStats st{};can_get_stats(st);
   alarms_diag(Channel::RX_RATE,st.rxPerSec,st.started);
   alarms_diag(Channel::RX_TOTAL,st.rxTotal,st.started);
   alarms_diag(Channel::RX_ERRORS,st.rxErrCnt,st.started);
   alarms_diag(Channel::TX_ERRORS,st.txErrCnt,st.started);
   alarms_diag(Channel::BUS_ERRORS,st.busErrors,st.started);
   alarms_diag(Channel::MISSED,st.rxMissed,st.started);
#endif
   alarms_diag(Channel::UI_FPS,g_uiStats.fps,g_uiStats.fps>0);
   alarms_diag(Channel::FRAME_MS,g_uiStats.frameMs,g_uiStats.fps>0);
 }
 const bool engineRunning = linked && ecu_channel_valid(d,Channel::RPM,now) && d.rpm>=SECRET_MAX_RPM;

 // ---- Driver select at boot (auto-confirms on timeout or engine start) ----
 if(driver_select_active()){
   if(driver_select_update(btn,tapped,tx,ty,engineRunning,now)){
     enterPage(0);
     display_flush_if_dirty();
   }
   return;
 }

 // ---- Easter-egg menu (DI0 hold 5 s, engine off only; see ui/easter_eggs.h) ----
 if(eggs_active()){
   // Back to the dash when asked (hold), if the engine starts, or on any critical engine alarm.
   if(eggs_update(btn,now) || engineRunning || engineCritical()){
     eggs_close();
     enterPage(page);
     display_flush_if_dirty();
   }
   return;  // touch and dash updates are paused while the menu is up
 }
 if(btn==ButtonEvent::LONG_PRESS && !engineRunning){
   eggs_enter(now);
   return;
 }

 // Normal navigation: touchscreen halves, or a short press on the DI0 button.
 if(tapped) enterPage(tx < SCREEN_W / 2 ? page - 1 : page + 1);
 if(btn==ButtonEvent::SHORT_PRESS) enterPage(page + 1);
 // Settings saved from the laptop (e.g. units): redraw the page so labels update now.
 static uint32_t seenGen=settings_generation();
 if(settings_generation()!=seenGen){ seenGen=settings_generation(); enterPage(page); }

 PAGES[page]->update(d,linked,now);
 sdStatusUpdate();
 statusUpdate(linked,now);
 display_flush_if_dirty();
 static uint32_t frames=0,start=0;
 frames++;
 g_uiStats.frameMs=millis()-frameStart;
 if(now-start>=1000){g_uiStats.fps=frames;frames=0;start=now;}
}
