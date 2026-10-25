#pragma once
#include <stdint.h>

// DI0 page button events:
//   PRESSED      the moment the button goes down (used for the game's jump)
//   SHORT_PRESS  released before the long-press time
//   LONG_PRESS   fired once while still held for longPressMs
enum class ButtonEvent : uint8_t { NONE, PRESSED, SHORT_PRESS, LONG_PRESS };

bool page_button_begin();
// longPressMs: hold time for LONG_PRESS (5 s on the dash, shorter inside easter eggs).
ButtonEvent page_button_poll(uint32_t longPressMs);
