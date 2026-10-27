#pragma once
#include <stdint.h>
#include "board/page_button.h"

// Driver menu, shown after the logo at boot, and again mid-session when the DI0 button
// gets tap, tap, tap, hold (engine off; see ui.cpp).
//   DI0 tap = next row, DI0 hold (Controls setting, 1 s) = select,
//   touchscreen: tap a row to pick it.
// After a name is picked it asks whether to record the session to SD. Picking a driver
// mid-session starts new log files for them.
// The last row opens the Wi-Fi screen: turn the Wi-Fi settings link on or off
// (settings/wifi_link.h) so the laptop app can connect without a cable.
// Safety: with no input for the auto-select time, or as soon as the engine starts, it
// takes the highlighted name at boot, or goes back to the dash unchanged mid-session.
// Driver names are edited in the laptop app (settings/settings.h).
void driver_select_begin(uint32_t now, bool midSession = false);
bool driver_select_active();
// Returns true on the frame the menu closes (show the dash then).
bool driver_select_update(ButtonEvent btn, bool tapped, int tx, int ty,
                          bool engineRunning, uint32_t now);
void driver_select_redraw();  // after something else drew over it (firmware update screen)
const char *driver_name();    // selected driver (after selection)
