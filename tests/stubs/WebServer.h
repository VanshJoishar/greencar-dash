#pragma once
#include <string>
#define HTTP_GET 1
class WebServer {
 public:
  explicit WebServer(int);
  void on(const char*,int,void(*)());
  template<class F> void onNotFound(F) {}
  void begin();
  void handleClient();
  void sendHeader(const char*, const char*);
  void send_P(int,const char*,const char*);
  void send(int,const char*,const char*);
};
