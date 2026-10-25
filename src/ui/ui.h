#pragma once
#include <Arduino.h>

struct UiStats {
  uint32_t fps = 0;
  uint32_t frameMs = 0;
};
extern UiStats g_uiStats;

void ui_begin();     // splash + first page
void ui_update();    // call as often as you like; it limits itself to UI_FRAME_MS
