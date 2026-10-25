#pragma once
#include <stdint.h>

// DVD-style screensaver: the team logo drifts around and changes colour every
// time it hits a wall. Perfect corner hits are counted. Only a small patch around
// the logo is redrawn each frame, so the RGB panel never shifts.
void screensaver_start(uint32_t now);
void screensaver_update(uint32_t now);
