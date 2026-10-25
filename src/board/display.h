#pragma once
#include <Arduino_GFX_Library.h>

extern Arduino_RGB_Display* gfx;   // the one and only drawing surface

bool display_begin();              // reset sequence + RGB panel + backlight
void display_mark_dirty();         // widgets call this whenever they draw
void display_flush_if_dirty();     // UI calls this once per frame
