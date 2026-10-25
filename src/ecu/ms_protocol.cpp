// MicroSquirt / MS2-Extra Simplified Dash Broadcasting decoder.
// TunerStudio: Dash Broadcasting=ON, Configuration=Automatic.
// 11-bit IDs 1512..1516, 500kbps, big-endian.
// Official specification: https://www.msextra.com/doc/pdf/Megasquirt_CAN_Broadcast.pdf
#include "ms_protocol.h"
#include "config.h"
#include <stdint.h>
static inline uint16_t u16(const uint8_t* d,int i){return (uint16_t)(((uint16_t)d[i]<<8)|d[i+1]);}
static inline int16_t s16(const uint8_t* d,int i){return (int16_t)u16(d,i);}
static inline float tempC(int16_t raw){
#if TEMP_FROM_FAHRENHEIT
  return (raw*0.1f-32.0f)/1.8f;
#else
  return raw*0.1f;
#endif
}
bool ms_decode(uint32_t id,const uint8_t* d,uint8_t dlc,EcuData& o){
  if(!d || dlc!=8 || id<MS_BASE_ID || id>MS_BASE_ID+4)return false;
  switch(id-MS_BASE_ID){
    case 0: // 1512: MAP, RPM, CLT, TPS
      o.map=s16(d,0)*0.1f; o.rpm=u16(d,2); o.clt=tempC(s16(d,4)); o.tps=s16(d,6)*0.1f; break;
    case 1: // 1513: injector PW1/PW2, MAT, spark advance
      o.pw1=u16(d,0)*0.001f; o.pw2=u16(d,2)*0.001f; o.mat=tempC(s16(d,4)); o.advance=s16(d,6)*0.1f; break;
    case 2: // 1514: AFR target 1, actual AFR 1, EGO correction
      o.afrTarget1=d[0]*0.1f; o.afr1=d[1]*0.1f; o.egoCor1=s16(d,2)*0.1f; break;
    case 3: // 1515: battery voltage, two optional sensors, knock retard
      o.batt=s16(d,0)*0.1f; o.knock=d[6]*0.1f; break;
    case 4: // 1516: optional VSS/TC/launch values not shown on UI
      break;
    default:return false;
  }
  return true;
}
