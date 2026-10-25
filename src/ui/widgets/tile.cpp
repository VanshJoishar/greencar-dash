#include "ui/widgets/tile.h"
#include "ui/widgets/text.h"
#include "board/display.h"
#include "ui/theme.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

void Tile::init(layout::Rect r,const char *label,const char *unit, Channel ch,NumberFormat fmt,bool compact){
 _r=r;_label=label;_unit=unit;_channel=ch;_format=fmt;_compact=compact;
 _first=true;_previous[0]=0;_previousFill=_previousEdge=0xFFFF;_previousFont=nullptr;
}
const font_assets::Font& Tile::valueFont() const {
 return _compact || _r.h < 105 ? font_assets::MINI : font_assets::NUMBER;
}
void Tile::drawPanel(uint16_t fill,uint16_t edge){
 gfx->fillRoundRect(_r.x,_r.y,_r.w,_r.h,11,fill);
 gfx->drawRoundRect(_r.x,_r.y,_r.w,_r.h,11,edge);
 txt::draw(_r.x+13,_r.y+7,_label,font_assets::SMALL,col::FG);
 if (_unit && *_unit) txt::right(_r.x+_r.w-13,_r.y+7,_unit,font_assets::SMALL,col::MUTED);
}
void Tile::drawStatic(){
 drawPanel(col::PANEL,col::PANEL_EDGE);
 _first=true;_previous[0]=0;_previousFill=_previousEdge=0xFFFF;_previousFont=nullptr;
 display_mark_dirty();
}
void Tile::update(float v,bool valid,uint32_t now){
 AlertLevel a = valid ? alarms_get(_channel):AlertLevel::NORMAL;
 uint16_t bg=col::PANEL,edge=col::PANEL_EDGE;
 if(a==AlertLevel::WARNING){bg=col::AMBER;edge=col::AMBER_EDGE;}
 else if(a==AlertLevel::CRITICAL){bg=alarms_flash_on(now) ? col::ALERT_RED : col::PANEL;edge=col::RED_EDGE;}
 char label[28];
 if(!valid || !isfinite(v)) snprintf(label,sizeof(label),"--");
 else if(_format==NumberFormat::DECIMAL_1) snprintf(label,sizeof(label),"%.1f",(double)v);
 else if(_format==NumberFormat::DECIMAL_2) snprintf(label,sizeof(label),"%.2f",(double)v);
 else if(_format==NumberFormat::COMPACT && fabsf(v)>=1000000.0f) snprintf(label,sizeof(label),"%.1fM",(double)(v/1000000.0f));
 else if(_format==NumberFormat::COMPACT && fabsf(v)>=1000.0f) snprintf(label,sizeof(label),"%.1fK",(double)(v/1000.0f));
 else snprintf(label,sizeof(label),"%.0f",(double)v);
 const font_assets::Font *f = &valueFont();
 if (txt::width(label,*f)>_r.w-20) f=&font_assets::MINI;
 if (txt::width(label,*f)>_r.w-20) f=&font_assets::LABEL;
 if (txt::width(label,*f)>_r.w-20) f=&font_assets::SMALL;
 bool stateChanged=_first || bg!=_previousFill || edge!=_previousEdge;
 bool textChanged=strcmp(label,_previous)!=0;
 if (!stateChanged && !textChanged) return;
 const int areaX=_r.x+3, areaY=_r.y+29, areaW=_r.w-6, areaH=_r.h-34;
 if (stateChanged) drawPanel(bg,edge);
 else if (f!=_previousFont) gfx->fillRect(areaX,areaY,areaW,areaH,bg);  // rare: font size changed
 int tx=_r.x+(_r.w-txt::width(label,*f))/2;
 if (tx<_r.x+4)tx=_r.x+4;
 int ty=_r.y+_r.h-f->height-7;
 // Redraw only the text band (kept below the label row), composed off-screen
 // and copied once, so the old value is never visibly blanked.
 const int bandTop=ty>areaY?ty:areaY;
 const int bandH=ty+f->height-bandTop;
 if (txt::canvasBegin(areaW,bandH,bg)) {
   txt::canvasText(tx-areaX,ty-bandTop,label,*f,col::FG);
   txt::canvasBlit(areaX,bandTop);
 } else {
   if (!stateChanged) gfx->fillRect(areaX,areaY,areaW,areaH,bg);
   txt::draw(tx,ty,label,*f,col::FG);
 }
 _previousFont=f;
 _previousFill=bg;_previousEdge=edge;
 strncpy(_previous,label,sizeof(_previous));_previous[sizeof(_previous)-1]=0;
 _first=false;
 display_mark_dirty();
}
