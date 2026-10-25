#include "ecu/ms_protocol.h"
#include "ecu/ecu_data.h"
#include "ui/limits.h"
#include "config.h"
#include <cassert>
#include <cmath>
#include <cstdio>
static bool eq(float a,float b){return fabsf(a-b)<0.06f;}
int main(){
  EcuData d{};
  uint8_t group0[8]={0x03,0xF2,0x0B,0xB8,0x03,0xE8,0x03,0x20}; // MAP101.0 RPM3000 CLT100F TPS80%
  uint8_t group1[8]={0x13,0x88,0,0,0x03,0x20,0x00,0xFA}; // PW5.0, MAT80F, advance25deg
  uint8_t group2[8]={147,125,0x03,0xE8,0,0,0,0}; // target14.7 actual12.5
  uint8_t group3[8]={0,138,0,0,0,0,0,0}; // 13.8V
  assert(!ecu_channel_valid(d,Channel::RPM,10));
  assert(ms_decode(MS_BASE_ID,group0,8,d));ecu_mark_group(d,0,100);
  assert(eq(d.map,101.0f)&&eq(d.rpm,3000.0f)&&eq(d.clt,37.7778f)&&eq(d.tps,80.0f));
  assert(ecu_channel_valid(d,Channel::RPM,110));
  assert(!ecu_channel_valid(d,Channel::INTAKE,110));
  assert(ms_decode(MS_BASE_ID+1,group1,8,d));ecu_mark_group(d,1,120);
  assert(eq(d.pw1,5)&&eq(d.mat,26.6667)&&eq(d.advance,25.0f));
  assert(ms_decode(MS_BASE_ID+2,group2,8,d));ecu_mark_group(d,2,130);
  assert(eq(d.afr1,12.5f));
  assert(ms_decode(MS_BASE_ID+3,group3,8,d));ecu_mark_group(d,3,140);
  assert(eq(d.batt,13.8f));
  assert(!ecu_channel_valid(d,Channel::BARO,150));
  assert(!ecu_channel_valid(d,Channel::RPM,1101));
  assert(ecu_channel_valid(d,Channel::BATTERY,1101));
  assert(!ms_decode(MS_BASE_ID+5,group0,8,d));
  assert(!ms_decode(MS_BASE_ID,group0,7,d));
  std::puts("PASS: simplified CAN decode and independent freshness");
}
