#include "settings/wifi_link.h"
#include "settings/config_link.h"
#include "config.h"
#include "ecu/ecu_data.h"
#include <Arduino.h>
#include <Update.h>
#include <WiFi.h>
#include <stdio.h>
#include <string.h>

namespace {
const IPAddress AP_IP(192, 168, 4, 1);
const IPAddress AP_MASK(255, 255, 255, 0);
constexpr uint32_t OTA_STALL_MS = 15000;   // no firmware data this long: give up

WiFiServer server(WIFI_TCP_PORT);
WiFiClient client;
bool on = false;
bool haveClient = false;
uint32_t lastLaptopMs = 0;
char line[96];
uint8_t lineLen = 0;

bool ota = false;
uint32_t otaTotal = 0, otaLeft = 0, otaLastData = 0;

// Replies are collected and sent together: one network packet per line would be slow.
class Reply : public Print {
 public:
  size_t write(uint8_t c) override {
    if (n == sizeof(buf)) send();
    buf[n++] = c;
    return 1;
  }
  size_t write(const uint8_t *p, size_t len) override {
    for (size_t i = 0; i < len; i++) write(p[i]);
    return len;
  }
  void send() {
    if (n && client.connected()) client.write(buf, n);
    n = 0;
  }

 private:
  uint8_t buf[1024];
  size_t n = 0;
};
Reply reply;

bool engineRunning() {
  EcuData d;
  ecu_snapshot(d);
  const uint32_t now = millis();
  return ecu_linked(d, now) && ecu_channel_valid(d, Channel::RPM, now) && d.rpm >= SECRET_MAX_RPM;
}

void otaAbort(const char *why) {
  Update.abort();
  ota = false;
  Serial.printf("[WIFI] Firmware update stopped: %s\n", why);
  if (client.connected()) client.printf("$ERR OTA %s\n", why);
}

void otaStart(const char *arg) {
  unsigned long size = 0;
  char md5[40] = "";
  if (sscanf(arg, "%lu %39s", &size, md5) < 1 || size == 0) {
    reply.print("$ERR OTA usage: $OTA <bytes> <md5>\n");
    return;
  }
  if (engineRunning()) {
    reply.print("$ERR OTA engine is running - stop it first\n");
    return;
  }
  if (!Update.begin(size)) {
    reply.printf("$ERR OTA %s\n", Update.errorString());
    return;
  }
  if (strlen(md5) == 32) Update.setMD5(md5);   // checked by Update.end()
  ota = true;
  otaTotal = otaLeft = size;
  otaLastData = millis();
  Serial.printf("[WIFI] Firmware update started, %lu bytes\n", size);
  reply.print("$OK OTA READY\n");
}

void otaReceive() {
  static uint8_t buf[4096];
  const uint32_t start = millis();
  while (otaLeft && client.available() && millis() - start < 100) {
    const size_t want = otaLeft < sizeof(buf) ? otaLeft : sizeof(buf);
    const int n = client.read(buf, want);
    if (n <= 0) break;
    if (Update.write(buf, (size_t)n) != (size_t)n) {
      otaAbort(Update.errorString());
      return;
    }
    otaLeft -= (uint32_t)n;
    otaLastData = millis();
  }
  if (otaLeft == 0) {
    if (Update.end()) {   // checks the size and MD5, then switches to the new firmware
      Serial.println("[WIFI] Firmware update done, restarting");
      client.print("$OK OTA DONE\n");
      client.flush();
      delay(500);
      client.stop();
      ESP.restart();
    }
    ota = false;
    Serial.printf("[WIFI] Firmware update failed: %s\n", Update.errorString());
    client.printf("$ERR OTA %s\n", Update.errorString());
    return;
  }
  if (millis() - otaLastData > OTA_STALL_MS) otaAbort("no data for 15 s");
}
}  // namespace

bool wifi_link_start() {
#if ENABLE_WIFI_TELEMETRY
  Serial.println("[WIFI] The telemetry hotspot is compiled in; settings link not started");
  return false;
#else
  if (on) return true;
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAPConfig(AP_IP, AP_IP, AP_MASK) || !WiFi.softAP(WIFI_SSID, WIFI_PASSWORD, 6, false, 2)) {
    Serial.println("[WIFI] Could not start the access point");
    WiFi.mode(WIFI_OFF);
    return false;
  }
  server.begin();
  server.setNoDelay(true);
  on = true;
  haveClient = false;
  lastLaptopMs = millis();
  lineLen = 0;
  Serial.printf("[WIFI] On: network %s, %s port %d. Free heap %u\n", WIFI_SSID,
                WiFi.softAPIP().toString().c_str(), WIFI_TCP_PORT, (unsigned)ESP.getFreeHeap());
  return true;
#endif
}

void wifi_link_stop() {
  if (!on) return;
  if (ota) otaAbort("Wi-Fi turned off");
  client.stop();
  server.end();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  on = false;
  haveClient = false;
  Serial.println("[WIFI] Off");
}

WifiState wifi_link_state() {
  if (!on) return WifiState::OFF;
  return haveClient ? WifiState::CONNECTED : WifiState::WAITING;
}

int wifi_link_ota_percent() {
  if (!ota || !otaTotal) return -1;
  return (int)((uint64_t)(otaTotal - otaLeft) * 100 / otaTotal);
}

void wifi_link_poll() {
  if (!on) return;
  const uint32_t now = millis();
  static uint32_t lastEngineCheck = 0;
  if (now - lastEngineCheck >= 250) {
    lastEngineCheck = now;
    if (engineRunning()) {
      Serial.println("[WIFI] Engine running");
      wifi_link_stop();
      return;
    }
  }

  // A new connection from the laptop replaces the old one (e.g. after the app reconnects).
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  WiFiClient incoming = server.accept();
#else
  WiFiClient incoming = server.available();
#endif
  if (incoming) {
    if (ota) otaAbort("another connection");
    client.stop();
    client = incoming;
    client.setNoDelay(true);
    lineLen = 0;
    Serial.println("[WIFI] Laptop connected");
  }

  const bool connected = client.connected();
  if (haveClient && !connected) Serial.println("[WIFI] Laptop disconnected");
  haveClient = connected;
  if (!haveClient) {
    if (ota) otaAbort("laptop disconnected");
    if (now - lastLaptopMs >= WIFI_IDLE_OFF_MS) {
      Serial.println("[WIFI] No laptop for a while");
      wifi_link_stop();
    }
    return;
  }
  lastLaptopMs = now;

  if (ota) {
    otaReceive();
    return;
  }
  while (client.available()) {
    const char c = (char)client.read();
    if (c != '\n' && c != '\r') {
      if (lineLen < sizeof(line) - 1) line[lineLen++] = c;
      continue;
    }
    line[lineLen] = 0;
    lineLen = 0;
    if (!line[0]) continue;
    if (!strncmp(line, "$OTA", 4) && (line[4] == ' ' || line[4] == 0)) {
      otaStart(line + 4);
      reply.send();
      if (ota) return;   // everything after this line is firmware data
      continue;
    }
    config_link_handle(line, reply);
  }
  reply.send();
}
