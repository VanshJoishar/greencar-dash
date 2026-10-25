#include "ui/screensaver.h"
#include "board/display.h"
#include "ui/screensaver_data.h"   // from tools/build_easter_eggs.py
#include "ui/theme.h"
#include "ui/widgets/text.h"
#include <Arduino.h>
#include <stdio.h>

namespace {
using screensaver_asset::W;
using screensaver_asset::H;
constexpr int SPEED = 3;               // px per frame each axis (~60 px/s at 20 FPS)

// Colours it cycles through on each bounce.
const uint16_t TINTS[] = {
  col::rgb(55, 194, 226),   // cyan
  col::rgb(52, 219, 155),   // team green
  col::rgb(255, 76, 83),    // red
  col::rgb(242, 159, 56),   // amber
  col::rgb(190, 110, 255),  // purple
  col::rgb(255, 230, 70),   // yellow
  col::rgb(255, 255, 255),  // white
};
constexpr int TINT_COUNT = sizeof(TINTS) / sizeof(TINTS[0]);

int x, y, vx, vy, prevX, prevY, tint, corners;
uint16_t palette[32];      // brightness level -> tinted RGB565

void buildPalette() {
  const uint16_t c = TINTS[tint];
  const int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  for (int l = 0; l < 32; l++)
    palette[l] = (uint16_t)(((r * l / 31) << 11) | ((g * l / 31) << 5) | (b * l / 31));
}

// Redraw the area covering the old and new logo positions in one pass.
void drawPatch() {
  const int x0 = min(x, prevX), y0 = min(y, prevY);
  const int x1 = max(x, prevX) + W, y1 = max(y, prevY) + H;
  if (!txt::canvasBegin(x1 - x0, y1 - y0, col::BG)) return;
  // Paint the logo pixels straight into the canvas via 1x1 fills (only ~14k pixels).
  for (int yy = 0; yy < H; yy++) {
    for (int xx = 0; xx < W; xx++) {
      const uint8_t l = pgm_read_byte(&screensaver_asset::DATA[yy * W + xx]);
      if (l) txt::canvasFill(x - x0 + xx, y - y0 + yy, 1, 1, palette[l]);
    }
  }
  txt::canvasBlit(x0, y0);
}

void drawCorners() {
  if (!corners) return;
  char b[24];
  snprintf(b, sizeof(b), "CORNERS: %d", corners);
  if (!txt::canvasBegin(160, font_assets::SMALL.height, col::BG)) return;
  txt::canvasText(0, 0, b, font_assets::SMALL, col::SOFT);
  txt::canvasBlit(10, 6);
}
}  // namespace

void screensaver_start(uint32_t now) {
  randomSeed(now ^ micros());
  x = prevX = random(0, 800 - W);
  y = prevY = random(30, 480 - H);
  vx = random(2) ? SPEED : -SPEED;
  vy = random(2) ? SPEED : -SPEED;
  tint = random(TINT_COUNT);
  corners = 0;
  buildPalette();
  gfx->fillScreen(col::BG);
  drawPatch();
  display_mark_dirty();
  display_flush_if_dirty();
}

void screensaver_update(uint32_t now) {
  (void)now;
  prevX = x;
  prevY = y;
  x += vx;
  y += vy;
  bool hitX = false, hitY = false;
  if (x <= 0)            { x = 0;           vx = SPEED;  hitX = true; }
  if (x >= 800 - W)      { x = 800 - W;     vx = -SPEED; hitX = true; }
  if (y <= 0)            { y = 0;           vy = SPEED;  hitY = true; }
  if (y >= 480 - H)      { y = 480 - H;     vy = -SPEED; hitY = true; }
  if (hitX || hitY) {
    tint = (tint + 1 + random(TINT_COUNT - 1)) % TINT_COUNT;   // always a different colour
    buildPalette();
  }
  drawPatch();
  if (hitX && hitY) corners++;  // the legendary corner hit
  // (Re)draw the counter after a corner hit or when the logo drifted over it.
  if (corners && ((hitX && hitY) || (min(y, prevY) < 26 && min(x, prevX) < 170))) drawCorners();
  display_flush_if_dirty();
}
