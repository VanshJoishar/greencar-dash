#pragma once
#include <stdint.h>
class Arduino_RGB_Display{public:
  void fillRect(int,int,int,int,uint16_t);
  void drawRect(int,int,int,int,uint16_t);
  void fillRoundRect(int,int,int,int,int,uint16_t);
  void drawRoundRect(int,int,int,int,int,uint16_t);
  void drawFastHLine(int,int,int,uint16_t);
  void fillCircle(int,int,int,uint16_t);
  void fillScreen(uint16_t);
  void flush();
  void draw16bitRGBBitmap(int,int,uint16_t*,int,int);
};
