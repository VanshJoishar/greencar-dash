#pragma once
#include <Arduino.h>
#include "ui/font_assets.h"

namespace txt {
int width(const char *s, const font_assets::Font &f);
void draw(int x, int y, const char *s, const font_assets::Font &f, uint16_t color);
void right(int rightX, int y, const char *s, const font_assets::Font &f, uint16_t color);
void center(int centerX, int y, const char *s, const font_assets::Font &f, uint16_t color);

// Off-screen canvas in internal RAM (up to 16384 pixels). Compose text on a
// background, then copy it to the screen in one pass. This avoids the visible
// "clear, then draw" flicker and halves the PSRAM traffic of a redraw.
bool canvasBegin(int w, int h, uint16_t bg);   // false if the box is too big
void canvasText(int x, int y, const char *s, const font_assets::Font &f, uint16_t color);
void canvasBlit(int x, int y);                 // copy the canvas to the screen at x,y
void canvasFill(int x, int y, int w, int h, uint16_t color);  // clipped rectangle on the canvas
// Clipped RGB565 bitmap (in flash) onto the canvas; pixels equal to `key` are transparent.
void canvasBitmap(int x, int y, const uint16_t *data, int w, int h, uint16_t key);
}
