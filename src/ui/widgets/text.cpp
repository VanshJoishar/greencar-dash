#include "ui/widgets/text.h"
#include "board/display.h"
#include <string.h>
namespace {
int glyphIndex(char ch,const font_assets::Font &f){
 const char *at=strchr(f.charset,ch);
 if (!at) at=strchr(f.charset,'?');
 return at ? (int)(at-f.charset):0;
}
font_assets::Glyph glyphAt(const font_assets::Font &f,int index){
 font_assets::Glyph g;
 // All assets in flash, accessible through pgm_read functions.
 g.offset=pgm_read_dword(&f.glyph[index].offset);
 g.width=pgm_read_byte(&f.glyph[index].width);
 return g;
}
void character(int x,int y,char c,const font_assets::Font &f,uint16_t color){
 font_assets::Glyph g=glyphAt(f,glyphIndex(c,f));
 for (int yy=0;yy<f.height;yy++){
   int xx=0;
   while (xx<g.width){
     uint32_t pos=(uint32_t)yy*g.width+xx;
     bool active=pgm_read_byte(f.bits+g.offset+(pos>>3)) & (0x80u>>(pos&7));
     if (!active){xx++;continue;}
     int start=xx;
     do {
       xx++;if(xx>=g.width)break;
       pos=(uint32_t)yy*g.width+xx;
     } while (pgm_read_byte(f.bits+g.offset+(pos>>3)) & (0x80u>>(pos&7)));
     gfx->fillRect(x+start,y+yy,xx-start,1,color);
   }
 }
}
}
int txt::width(const char *s,const font_assets::Font &f){
 int sum=0;
 if (!s) return 0;
 while (*s){auto g=glyphAt(f,glyphIndex(*s++ ,f)); sum+=g.width+f.spacing;}
 return sum ? sum-f.spacing:0;
}
void txt::draw(int x,int y,const char *s,const font_assets::Font &f,uint16_t color){
 if(!s)return;
 while(*s){auto g=glyphAt(f,glyphIndex(*s,f));character(x,y,*s++,f,color);x+=g.width+f.spacing;}
 display_mark_dirty();
}
void txt::right(int rx,int y,const char *s,const font_assets::Font &f,uint16_t color){draw(rx-width(s,f),y,s,f,color);}
void txt::center(int cx,int y,const char *s,const font_assets::Font &f,uint16_t color){draw(cx-width(s,f)/2,y,s,f,color);}

namespace {
constexpr int CANVAS_PX = 16384;   // 32 KB, lives in internal SRAM (not PSRAM)
uint16_t s_canvas[CANVAS_PX];
int s_cw = 0, s_ch = 0;
}
bool txt::canvasBegin(int w,int h,uint16_t bg){
 if (w<=0 || h<=0 || w*h>CANVAS_PX){s_cw=s_ch=0;return false;}
 s_cw=w;s_ch=h;
 for (int i=0;i<w*h;i++) s_canvas[i]=bg;
 return true;
}
void txt::canvasText(int x,int y,const char *s,const font_assets::Font &f,uint16_t color){
 if (!s || !s_cw) return;
 while (*s){
   font_assets::Glyph g=glyphAt(f,glyphIndex(*s++,f));
   for (int yy=0;yy<f.height;yy++){
     const int py=y+yy;
     if (py<0 || py>=s_ch) continue;
     uint16_t *row=s_canvas+py*s_cw;
     for (int xx=0;xx<g.width;xx++){
       const int px=x+xx;
       if (px<0 || px>=s_cw) continue;
       const uint32_t pos=(uint32_t)yy*g.width+xx;
       if (pgm_read_byte(f.bits+g.offset+(pos>>3)) & (0x80u>>(pos&7))) row[px]=color;
     }
   }
   x+=g.width+f.spacing;
 }
}
void txt::canvasFill(int x,int y,int w,int h,uint16_t color){
 if (!s_cw) return;
 int x0=x<0?0:x, y0=y<0?0:y;
 int x1=x+w>s_cw?s_cw:x+w, y1=y+h>s_ch?s_ch:y+h;
 for (int yy=y0;yy<y1;yy++) for (int xx=x0;xx<x1;xx++) s_canvas[yy*s_cw+xx]=color;
}
void txt::canvasBitmap(int x,int y,const uint16_t *data,int w,int h,uint16_t key){
 if (!s_cw || !data) return;
 for (int yy=0;yy<h;yy++){
   const int py=y+yy;
   if (py<0 || py>=s_ch) continue;
   for (int xx=0;xx<w;xx++){
     const int px=x+xx;
     if (px<0 || px>=s_cw) continue;
     const uint16_t c=pgm_read_word(&data[yy*w+xx]);
     if (c!=key) s_canvas[py*s_cw+px]=c;
   }
 }
}
void txt::canvasBlit(int x,int y){
 if (!s_cw) return;
 gfx->draw16bitRGBBitmap(x,y,s_canvas,s_cw,s_ch);
 display_mark_dirty();
}
