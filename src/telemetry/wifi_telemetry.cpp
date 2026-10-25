// Compiled only when ENABLE_WIFI_TELEMETRY is 1 (src/config.h).
#include "config.h"
#if ENABLE_WIFI_TELEMETRY

#include "telemetry/wifi_telemetry.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <math.h>
#include <stdio.h>

#include "config.h"
#include "ecu/ecu_data.h"
#include "ecu/can_link.h"

namespace wifi_telemetry {
namespace {

// Change the password before using this at a public event.
constexpr char AP_SSID[] = "GreenCar-Telemetry";
constexpr char AP_PASSWORD[] = "GC-Telemetry-2026";
const IPAddress AP_IP(192, 168, 4, 1);
const IPAddress AP_MASK(255, 255, 255, 0);
WebServer server(80);
bool serverStarted = false;

// The page is stored in flash; the browser handles all gauge rendering.
const char PAGE_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>GreenCar | MicroSquirt Telemetry</title>
<style>
:root{color-scheme:dark;--bg:#080c12;--panel:#151e29;--border:#2d3948;--text:#f2f6fb;--dim:#a0b0c1;--aqua:#39cbe8;--ok:#46db9c;--err:#ff6472}
*{box-sizing:border-box}body{margin:0;padding:20px;background:var(--bg);font-family:system-ui,-apple-system,Segoe UI,Arial,sans-serif;color:var(--text)}
main{max-width:950px;margin:auto}header{display:flex;align-items:center;justify-content:space-between;gap:12px;margin:0 0 18px}
.brand{font-size:24px;letter-spacing:.09em;font-weight:850}.brand b{color:var(--aqua)}.sub{font-size:12px;letter-spacing:.1em;color:var(--dim);margin-top:3px}
#status{font-size:12px;font-weight:bold;padding:9px 12px;border-radius:100px;border:1px solid var(--border)}.ok{color:var(--ok);border-color:#267259!important}.bad{color:var(--err);border-color:#75333c!important}
.panel{background:var(--panel);border:1px solid var(--border);border-radius:14px;padding:18px}.big{margin-bottom:14px;text-align:center}
.label{color:var(--dim);font-size:12px;letter-spacing:.08em;font-weight:700}.rpm{font-size:clamp(75px,16vw,156px);font-weight:850;letter-spacing:-.05em;line-height:1.1;font-variant-numeric:tabular-nums}.units{color:var(--dim);font-size:16px;margin-left:5px}
.bar{height:13px;background:#293743;border-radius:20px;overflow:hidden;margin-top:16px}.barFill{height:100%;width:0;background:var(--aqua);transition:width .1s linear}
.grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:12px}.value{font-size:clamp(27px,5vw,49px);font-weight:760;margin-top:8px;font-variant-numeric:tabular-nums}
footer{margin-top:14px;display:flex;flex-wrap:wrap;justify-content:space-between;gap:12px;color:var(--dim);font-size:12px}
@media(max-width:650px){body{padding:12px}.grid{grid-template-columns:repeat(2,minmax(0,1fr));gap:9px}.panel{padding:13px}.brand{font-size:18px}}
</style></head><body><main>
<header><div><div class="brand">GREEN<b>CAR</b></div><div class="sub">MICROSQUIRT · READ-ONLY TELEMETRY</div></div><div id="status">CONNECTING</div></header>
<section class="panel big"><div class="label">ENGINE SPEED</div><div class="rpm"><span id="rpm">--</span><span class="units">RPM</span></div><div class="bar"><div class="barFill" id="bar"></div></div></section>
<section class="grid">
<div class="panel"><div class="label">COOLANT</div><div class="value"><span id="clt">--</span><span class="units">°C</span></div></div>
<div class="panel"><div class="label">THROTTLE</div><div class="value"><span id="tps">--</span><span class="units">%</span></div></div>
<div class="panel"><div class="label">MAP</div><div class="value"><span id="map">--</span><span class="units">kPa</span></div></div>
<div class="panel"><div class="label">AFR</div><div class="value"><span id="afr">--</span></div></div>
<div class="panel"><div class="label">BATTERY</div><div class="value"><span id="batt">--</span><span class="units">V</span></div></div>
<div class="panel"><div class="label">INTAKE AIR</div><div class="value"><span id="mat">--</span><span class="units">°C</span></div></div>
<div class="panel"><div class="label">IGNITION ADVANCE</div><div class="value"><span id="advance">--</span><span class="units">°</span></div></div>
<div class="panel"><div class="label">INJECTOR PULSE</div><div class="value"><span id="pw">--</span><span class="units">ms</span></div></div>
<div class="panel"><div class="label">CAN RX RATE</div><div class="value"><span id="fps">--</span><span class="units">fps</span></div></div>
</section>
<footer><span id="source">Source: connecting</span><span id="details">Waiting for telemetry</span><span>192.168.4.1 · Local Wi-Fi only</span></footer>
</main><script>
const el=x=>document.getElementById(x);
function show(id,v,d=0){el(id).textContent=(typeof v==='number'&&Number.isFinite(v))?v.toFixed(d):'--'}
async function poll(){
 try{
  const r=await fetch('/api/telemetry',{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);
  const v=await r.json(); const sim=v.mode==='SIM'; const online=v.ecu_online;
  el('status').textContent=sim?'SIMULATION':online?'ECU ONLINE':'ECU OFFLINE';
  el('status').className=(online?'ok':'bad');
  show('rpm',v.rpm,0);show('clt',v.coolant_c,1);show('tps',v.tps_pct,1);
  show('map',v.map_kpa,1);show('afr',v.afr,1);show('batt',v.battery_v,1);
  show('mat',v.intake_c,1);show('advance',v.advance_deg,1);show('pw',v.pw_ms,2);
  el('fps').textContent=sim?'SIM':v.rx_fps;
  const fill=Math.max(0,Math.min(100,(v.rpm||0)*100/(v.rpm_bar_max||12000)));
  el('bar').style.width=fill.toFixed(1)+'%';
  el('source').textContent=sim?'Source: ESP32 simulator':'Source: MicroSquirt CAN';
  el('details').textContent='Uptime '+Math.floor(v.uptime_ms/1000)+'s · Wi-Fi clients '+v.clients+' · Heap '+Math.round(v.heap_free/1024)+' KiB';
 }catch(e){el('status').textContent='CONNECTION LOST';el('status').className='bad';}
 setTimeout(poll,200); // up to 5 requests/second, no overlapping requests
}
poll();
</script></body></html>)HTML";

void jsonFloat(char* out, size_t len, bool valid, float value, unsigned decimals) {
  if (!valid || !isfinite(value)) snprintf(out, len, "null");
  else snprintf(out, len, "%.*f", static_cast<int>(decimals), static_cast<double>(value));
}

void sendHome() {
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html", PAGE_HTML);
}

void sendTelemetry() {
  EcuData d;
  ecu_snapshot(d);  // same thread-safe snapshot as the physical dashboard
  const uint32_t now = millis();  // read after the snapshot so it is never older than the data
  const bool linked = ecu_linked(d, now);

  char rpm[20], clt[20], tps[20], map[20], afr[20], batt[20], mat[20], advance[20], pw[20];
  jsonFloat(rpm, sizeof rpm, linked && ecu_channel_valid(d, Channel::RPM, now), d.rpm, 0);
  jsonFloat(clt, sizeof clt, linked && ecu_channel_valid(d, Channel::COOLANT, now), d.clt, 1);
  jsonFloat(tps, sizeof tps, linked && ecu_channel_valid(d, Channel::TPS, now), d.tps, 1);
  jsonFloat(map, sizeof map, linked && ecu_channel_valid(d, Channel::MAP, now), d.map, 1);
  jsonFloat(afr, sizeof afr, linked && ecu_channel_valid(d, Channel::AFR, now), d.afr1, 1);
  jsonFloat(batt, sizeof batt, linked && ecu_channel_valid(d, Channel::BATTERY, now), d.batt, 1);
  jsonFloat(mat, sizeof mat, linked && ecu_channel_valid(d, Channel::INTAKE, now), d.mat, 1);
  jsonFloat(advance, sizeof advance, linked && ecu_channel_valid(d, Channel::ADVANCE, now), d.advance, 1);
  jsonFloat(pw, sizeof pw, linked && ecu_channel_valid(d, Channel::INJ_PW, now), d.pw1, 2);

  unsigned long rxFps = 0, busErrors = 0;
#if !USE_SIM_DATA
  CanStats stats{};
  can_get_stats(stats);
  rxFps = stats.rxPerSec;
  busErrors = stats.busErrors;
#endif

  // Fixed-size buffer: no dynamic JSON allocation, unavailable values are JSON null.
  char result[640];
  snprintf(result, sizeof result,
    "{\"mode\":\"%s\",\"ecu_online\":%s,\"uptime_ms\":%lu,"
    "\"rpm\":%s,\"coolant_c\":%s,\"tps_pct\":%s,\"map_kpa\":%s,"
    "\"afr\":%s,\"battery_v\":%s,\"intake_c\":%s,\"advance_deg\":%s,\"pw_ms\":%s,"
    "\"rpm_bar_max\":%u,\"rx_fps\":%lu,\"bus_errors\":%lu,"
    "\"clients\":%u,\"heap_free\":%u,\"psram_free\":%u}",
#if USE_SIM_DATA
    "SIM",
#else
    "ECU",
#endif
    linked ? "true" : "false", static_cast<unsigned long>(now),
    rpm, clt, tps, map, afr, batt, mat, advance, pw,
    static_cast<unsigned>(RPM_BAR_MAX), rxFps, busErrors,
    static_cast<unsigned>(WiFi.softAPgetStationNum()),
    static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getFreePsram()));
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
  server.send(200, "application/json", result);
}

} // namespace

void begin() {
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAPConfig(AP_IP, AP_IP, AP_MASK)) {
    Serial.println("[WIFI] Failed to configure local AP address");
    return;
  }
  if (!WiFi.softAP(AP_SSID, AP_PASSWORD, 6, false, 2)) {
    Serial.println("[WIFI] Failed to start access point");
    return;
  }
  server.on("/", HTTP_GET, sendHome);
  server.on("/api/telemetry", HTTP_GET, sendTelemetry);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  server.begin();
  serverStarted = true;
  Serial.printf("[WIFI] Network: %s, IP: %s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
  Serial.printf("[WIFI] Heap after startup: %u bytes\n", (unsigned)ESP.getFreeHeap());
}

void update() {
  if (serverStarted) server.handleClient();
}

} // namespace wifi_telemetry

#endif // ENABLE_WIFI_TELEMETRY
