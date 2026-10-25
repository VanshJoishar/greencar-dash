#pragma once
#include <stdint.h>
#include <string>
class IPAddress {public: IPAddress(uint8_t,uint8_t,uint8_t,uint8_t); std::string toString() const;};
#define WIFI_AP 2
struct WiFiClass {
  bool mode(int);
  bool softAPConfig(const IPAddress&,const IPAddress&,const IPAddress&);
  bool softAP(const char*,const char*,int,bool,int);
  unsigned softAPgetStationNum();
  IPAddress softAPIP();
};
extern WiFiClass WiFi;
