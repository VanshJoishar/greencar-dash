#pragma once
#include <stdint.h>
#include <time.h>

// Onboard PCF85063 real-time clock (I2C 0x51, shares the touch/expander bus).
// Read once at boot; wall-clock time afterwards = boot time + millis().
//
// If the clock lost its time (no backup power), it is set once to the firmware
// build time right after flashing. After a later power loss the time is marked
// unknown rather than guessed. Set it exactly over USB serial with:
//     T 2026-10-22 14:30:05     (handled by settings/config_link.cpp; the laptop app has a button)
bool rtc_begin();                                  // call from setup(), after I2C is up
bool rtc_valid();
bool rtc_wall_time(uint32_t atMillis, struct tm &out);  // false if time unknown
bool rtc_set(const struct tm &t);                  // also makes the time valid
