#pragma once
#include <Arduino.h>

bool touch_begin();                      // finds the GT911 (0x5D or 0x14)
bool touch_tap(int16_t& x, int16_t& y);  // true once per new finger-down
