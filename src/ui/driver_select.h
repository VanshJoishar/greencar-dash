#pragma once
#include <stdint.h>
#include "board/page_button.h"

// Boot-time driver selection, shown after the logo and before the dash.
//   DI0 tap = next name, DI0 hold (Controls setting, 1 s) = confirm,
//   touchscreen: tap a name to pick it.
// After a name is picked it asks whether to record the session to SD.
// Safety: auto-confirms the highlighted name after the auto-select time
// without input, and immediately if the engine starts.
// Driver names are edited in the laptop app (settings/settings.h).
void driver_select_begin(uint32_t now);
bool driver_select_active();
// Returns true on the frame the selection finished (start the dash then).
bool driver_select_update(ButtonEvent btn, bool tapped, int tx, int ty,
                          bool engineRunning, uint32_t now);
const char *driver_name();   // selected driver (after selection)
