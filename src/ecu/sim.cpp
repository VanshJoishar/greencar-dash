#include "sim.h"
#include "ecu_data.h"
#include "fuel.h"
#include <math.h>

void sim_update() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 50) return;  // 20 Hz simulated samples, like the ECU broadcast
  last = now;

  float t = now / 1000.0f;
  float ph = fmodf(t, 24.0f) / 24.0f;               // 24 s rev sweep
  float tri = ph < 0.5f ? ph * 2.0f : (1.0f - ph) * 2.0f;

  EcuData d;
  d.seconds = t;
  d.rpm  = 1200.0f + 9800.0f * tri;
  d.tps  = tri * 100.0f;
  d.map  = 30.0f + tri * 70.0f;
  // BARO is not part of simplified broadcasting: leave unavailable.
  d.mat  = 38.0f;
  d.clt  = 70.0f + 38.0f * (0.5f + 0.5f * sinf(t / 12.0f));
  d.batt = 13.7f + 0.4f * sinf(t * 0.7f);
  d.afr1 = 14.7f - tri * 2.4f;
  d.afrTarget1 = 14.7f - tri * 2.2f;
  d.advance = 10.0f + tri * 22.0f;
  d.pw1  = 2.0f + tri * 8.0f;
  for (uint8_t g = 0; g < 4; ++g) ecu_mark_group(d, g, now);
  ecu_publish(d);
  fuel_update(d, now);
}
