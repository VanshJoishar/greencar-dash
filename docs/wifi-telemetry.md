# Wi-Fi telemetry interface

A local ESP32-S3 access point is started at around 7 seconds into uptime (after the 3-second SAE boot logo and initial UI). It uses the ESP32 Arduino framework's built-in `WiFi.h` + `WebServer.h`. Browser-side JavaScript polls `/api/telemetry` at about 5 Hz; CAN reception and the physical dashboard are unaffected at the code/data-model level (performance still requires a real-board test).

- Network SSID: `GreenCar-Telemetry`
- WPA2 password: `GC-Telemetry-2026` (change before public use)
- IP: `192.168.4.1`
- HTML dashboard: `http://192.168.4.1/`
- JSON API: `http://192.168.4.1/api/telemetry`
- Access: two nearby clients, **local only**, no Internet/cloud
- Telemetry: MicroSquirt RPM, coolant, MAP, TPS, AFR, battery, IAT, ignition advance, injector pulsewidth, CAN receive rate
- Missing data: JSON `null`, UI `--`; no CAN control commands

For an A/B test disable in `src/config.h`: `#define ENABLE_WIFI_TELEMETRY 0`. Changes to Wi-Fi SSID/password go in `src/telemetry/wifi_telemetry.cpp`.
