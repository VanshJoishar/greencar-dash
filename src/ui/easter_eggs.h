#pragma once
#include <stdint.h>
#include "board/page_button.h"

// Hidden easter-egg menu on the DI0 button (engine off only, see ui.cpp):
//   dash:  hold 5 s            -> open menu at the first item (the photo)
//   menu:  tap                 -> next item (wraps around)
//          hold 1.5 s          -> play (games) or back to the dash (pictures, screensaver)
//   game:  tap = jump, hold 1.5 s -> back to the dash
void eggs_enter(uint32_t now);
bool eggs_active();
// Handle one UI frame. Returns true when the user asked to go back to the dash.
bool eggs_update(ButtonEvent btn, uint32_t now);
void eggs_close();
