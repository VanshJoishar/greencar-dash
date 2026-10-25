#pragma once
// Read-only telemetry website hosted on the ESP32-S3 at 192.168.4.1.
namespace wifi_telemetry {
void begin();
void update();
}
