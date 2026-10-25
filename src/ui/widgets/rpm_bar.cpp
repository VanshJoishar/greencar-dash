#include "ui/widgets/rpm_bar.h"
#include "board/display.h"
#include "ui/limits.h"
#include "ui/alarms.h"
#include "ui/theme.h"
#include "config.h"
#include "settings/settings.h"
void RpmBar::init(int x,int y,int w,int h,int n,float maxRpm){
 _x=x;_y=y;_w=w;_h=h;_n=n;_max=maxRpm;
 _lastLit=-1;_lastPhase=-1;
}
void RpmBar::drawSeg(int i,uint16_t c){
 const int pitch=(_w+_n-1)/_n;
 int x=_x+i*pitch;
 int w=pitch-3;
 if(x+w>_x+_w)w=_x+_w-x;
 if(w>0) gfx->fillRoundRect(x,_y,w,_h,3,c);
}
void RpmBar::drawStatic(){
 for(int i=0;i<_n;i++)drawSeg(i,col::PANEL_EDGE);
 _lastLit=-1;_lastPhase=-1;
 display_mark_dirty();
}
void RpmBar::update(float rpm,bool valid,uint32_t now){
 int lit=valid ? (int)(rpm*_n/_max+0.5f):0;
 if (lit < 0) lit=0;
 if (lit > _n) lit=_n;
 const bool flash=valid && rpm>=cfg().rpmShiftFlash;
 int phase=flash ? (alarms_flash_on(now)?1:0):2;
 if(lit==_lastLit && phase==_lastPhase) return;

 // Repaint the entire bar only if flash phase changed or this is the
 // first update. Otherwise, repaint only the segments that switched state.
 const bool redrawAll = _lastLit < 0 || phase != _lastPhase;
 const int first = redrawAll ? 0 : (lit < _lastLit ? lit : _lastLit);
 const int last = redrawAll ? _n : (lit > _lastLit ? lit : _lastLit);
 for(int i=first;i<last;i++){
   float zone=(i+1)*_max/_n;
   uint16_t c=col::PANEL_EDGE;
   if(i<lit){
     c=zone>=cfg().rpmShiftWarn ? col::RED_EDGE:col::ACCENT;
     if(flash && phase==0)c=col::PANEL_EDGE;
   }
   drawSeg(i,c);
 }
 _lastLit=lit;_lastPhase=phase;
 if(first<last) display_mark_dirty();
}
