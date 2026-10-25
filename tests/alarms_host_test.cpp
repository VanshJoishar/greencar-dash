// Compile on host with -I tests/stubs as part of developer validation.
#include "ui/alarms.h"
#include <cassert>
#include <cstdio>
int main(){
 EcuData d{};
 d.clt=90;d.mat=37;d.rpm=3000;d.batt=13.8;
 for (uint8_t group=0;group<4;++group) ecu_mark_group(d,group,0);
 alarms_update(d,true,0);
 assert(alarms_get(Channel::COOLANT)==AlertLevel::NORMAL);
 assert(alarms_worst()==AlertLevel::NORMAL);
 d.clt=99;alarms_update(d,true,100);
 assert(alarms_get(Channel::COOLANT)==AlertLevel::WARNING);
 d.clt=107;alarms_update(d,true,200);
 assert(alarms_get(Channel::COOLANT)==AlertLevel::CRITICAL);
 d.clt=104;alarms_update(d,true,300); // hysteresis: remain critical
 assert(alarms_get(Channel::COOLANT)==AlertLevel::CRITICAL);
 d.clt=101;alarms_update(d,true,400);
 assert(alarms_get(Channel::COOLANT)==AlertLevel::WARNING);
 d.clt=95;alarms_update(d,true,500);
 assert(alarms_get(Channel::COOLANT)==AlertLevel::NORMAL);
 d.tps=100;alarms_update(d,true,600); // TPS alerts disabled by default
 assert(alarms_get(Channel::TPS)==AlertLevel::NORMAL);
 d.batt=11.4;alarms_update(d,true,800);
 assert(alarms_get(Channel::BATTERY)==AlertLevel::CRITICAL);
 alarms_update(d,false,900); // stale link clears measured-value alerts
 assert(alarms_get(Channel::BATTERY)==AlertLevel::NORMAL);
 alarms_diag(Channel::BUS_ERRORS,0,true);
 assert(alarms_get(Channel::BUS_ERRORS)==AlertLevel::NORMAL);
 alarms_diag(Channel::BUS_ERRORS,1,true);
 assert(alarms_get(Channel::BUS_ERRORS)==AlertLevel::WARNING);
 alarms_diag(Channel::BUS_ERRORS,6,true);
 assert(alarms_get(Channel::BUS_ERRORS)==AlertLevel::CRITICAL);
 alarms_clear_diag();
 assert(alarms_worst()==AlertLevel::NORMAL);
 assert(alarms_flash_on(0) && !alarms_flash_on(220) && alarms_flash_on(440));
 std::puts("OK: 17 alert tests passed");
}
