#pragma once
#include <Arduino.h>
class RpmBar {
public:
 void init(int x,int y,int totalW,int h,int n,float maxRpm);
 void drawStatic();
 void update(float rpm,bool valid,uint32_t now);
private:
 void drawSeg(int i,uint16_t c);
 int _x=0,_y=0,_w=0,_h=0,_n=0,_lastLit=-1,_lastPhase=-1;
 float _max=12000;
};
