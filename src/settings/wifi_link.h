#pragma once
#include <stdint.h>

// Wi-Fi settings link. The dash makes its own network (WIFI_SSID / WIFI_PASSWORD in
// config.h) and the laptop app connects to 192.168.4.1, port WIFI_TCP_PORT. It takes the
// same text commands as USB (settings/config_link.h), plus a firmware update:
//   $OTA <bytes> <md5 hex>  -> $OK OTA READY, then the app sends the raw firmware.bin,
//                              then $OK OTA DONE (the dash restarts) | $ERR OTA <reason>
// Off at power-on; turned on from the driver menu. Turns itself off when the engine
// starts, or after WIFI_IDLE_OFF_MS without a laptop connected.
enum class WifiState : uint8_t { OFF, WAITING, CONNECTED };

bool wifi_link_start();          // false if the radio could not start
void wifi_link_stop();
WifiState wifi_link_state();
int wifi_link_ota_percent();     // firmware update progress 0-100, or -1 when none is running
void wifi_link_poll();           // call from loop()
