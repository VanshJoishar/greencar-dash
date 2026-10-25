#include "ui/dino.h"
#include "board/display.h"
#include "ui/theme.h"
#include "ui/widgets/text.h"
#include "ui/runner_sprite_data.h"   // Baxter, from tools/build_easter_eggs.py
#include <Arduino.h>
#include <Preferences.h>
#include <stdio.h>

namespace {
// ---- Cone sprite: '#' orange, 'w' white, 'b' dark base, anything else transparent ----
const char *const CONE[] = {
  "    ##    ",
  "    ##    ",
  "   #ww#   ",
  "   #ww#   ",
  "   ####   ",
  "  ######  ",
  "  #wwww#  ",
  "  #wwww#  ",
  "  ######  ",
  " ######## ",
  " ######## ",
  "bbbbbbbbbb",
  "bbbbbbbbbb",
};
constexpr uint16_t CONE_ORANGE = col::rgb(255, 110, 0);
constexpr uint16_t CONE_BASE = col::rgb(60, 60, 60);
constexpr uint16_t SPRITE_WHITE = col::rgb(255, 255, 255);

// ---- Geometry (screen pixels). The cone is pixel art drawn at 3x scale. ----
constexpr int S = 3;
constexpr int DINO_W = runner_asset::W, DINO_H = runner_asset::H;   // Baxter
constexpr int CONE_W = 10 * S, CONE_H = 13 * S;
constexpr int GROUND = 360;                 // sprites stand on this line
constexpr int GROUND_LINE_Y = GROUND + 1;
constexpr int DINO_X = 90;
constexpr int CONE_Y = GROUND - CONE_H;
constexpr int MAX_CONES = 4;

// ---- Tuning (per UI frame, ~20 per second) ----
constexpr float GRAVITY = 5.0f;
constexpr float JUMP_V = -34.0f;            // ~115 px high, ~0.7 s in the air
constexpr float START_SPEED = 11.0f;
constexpr float MAX_SPEED = 22.0f;
constexpr float SPEED_GAIN = 0.006f;
constexpr uint32_t RETRY_LOCKOUT_MS = 600;  // ignore taps right after a crash

struct Cone { bool active; float x, prevX; int count; };

Cone cones[MAX_CONES];
float dinoY, prevDrawY, vy, speed, distance, nextGap;
bool onGround, dead;
int frame, score, shownScore, best = -1;
uint32_t deadAt;

void loadBest() {
  if (best >= 0) return;
  Preferences p;
  p.begin("dino", true);
  best = p.getInt("best", 0);
  p.end();
}

void saveBest() {
  Preferences p;
  p.begin("dino", false);
  p.putInt("best", best);
  p.end();
}

// Draw a sprite into the off-screen canvas whose top-left is (ox, oy) on screen.
void sprite(const char *const *rows, int nRows, int sx, int sy, int ox, int oy,
            uint16_t main, int scale = S) {
  for (int r = 0; r < nRows; r++) {
    for (int c = 0; rows[r][c]; c++) {
      const char ch = rows[r][c];
      uint16_t color;
      if (ch == '#') color = main;
      else if (ch == 'w') color = SPRITE_WHITE;
      else if (ch == 'b') color = CONE_BASE;
      else continue;
      txt::canvasFill(sx - ox + c * scale, sy - oy + r * scale, scale, scale, color);
    }
  }
}

// Baxter bobs 3 px while running on the ground, so he looks like he is moving.
int drawY() { return (int)dinoY - ((onGround && (frame / 3) % 2) ? 3 : 0); }

void drawRunner(int x, int y, int ox, int oy) {
  txt::canvasBitmap(x - ox, y - oy, runner_asset::DATA, runner_asset::W, runner_asset::H, runner_asset::KEY);
}

// Recompose one screen rectangle (everything that overlaps it) and copy it once.
void compose(int x0, int y0, int x1, int y1) {
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > 800) x1 = 800;
  if (y1 > GROUND_LINE_Y + 3) y1 = GROUND_LINE_Y + 3;
  if (x1 <= x0 || y1 <= y0) return;
  if (!txt::canvasBegin(x1 - x0, y1 - y0, col::BG)) return;
  txt::canvasFill(0, GROUND_LINE_Y - y0, x1 - x0, 3, col::PANEL_EDGE);
  for (const Cone &c : cones) {
    if (!c.active) continue;
    for (int k = 0; k < c.count; k++)
      sprite(CONE, 13, (int)c.x + k * CONE_W, CONE_Y, x0, y0, CONE_ORANGE);
  }
  drawRunner(DINO_X, drawY(), x0, y0);
  txt::canvasBlit(x0, y0);
}

void drawScore() {
  char b[40];
  snprintf(b, sizeof(b), "BEST %05d   %05d", best, score);
  if (!txt::canvasBegin(300, 24, col::BG)) return;
  const int w = txt::width(b, font_assets::LABEL);
  txt::canvasText(300 - w, 0, b, font_assets::LABEL, col::FG);
  txt::canvasBlit(480, 20);
  shownScore = score;
}

void centerLine(int y, const char *s, const font_assets::Font &f, uint16_t color) {
  if (!txt::canvasBegin(440, f.height, col::BG)) return;
  txt::canvasText((440 - txt::width(s, f)) / 2, 0, s, f, color);
  txt::canvasBlit(180, y);
}

void spawnCone() {
  for (Cone &c : cones) {
    if (c.active) continue;
    c.active = true;
    c.x = c.prevX = 800;
    c.count = (score > 150 && random(100) < 25) ? 2 : 1;   // double cones later on
    nextGap = random(260, 520) + speed * 12.0f;
    return;
  }
}

bool hit(const Cone &c) {
  const int dx = DINO_X + 12, dy = (int)dinoY + 18, dw = DINO_W - 24, dh = DINO_H - 20;  // body only
  const int cx = (int)c.x + 6, cy = CONE_Y + 9, cw = c.count * CONE_W - 12, ch = CONE_H - 9;
  return dx < cx + cw && cx < dx + dw && dy < cy + ch && cy < dy + dh;
}
}  // namespace

void dino_draw_title_overlay() {
  loadBest();
  // Baxter and the cone are part of the title card image; only the score is live.
  char b[24];
  snprintf(b, sizeof(b), "BEST %d", best);
  centerLine(298, b, font_assets::LABEL, col::MUTED);
  display_mark_dirty();
}

void dino_start(uint32_t now) {
  (void)now;
  loadBest();
  randomSeed(micros());
  for (Cone &c : cones) c.active = false;
  dinoY = GROUND - DINO_H;
  vy = 0;
  onGround = true;
  dead = false;
  speed = START_SPEED;
  distance = 0;
  nextGap = 300;
  frame = 0;
  score = 0;
  shownScore = -1;

  gfx->fillScreen(col::BG);
  gfx->fillRect(0, GROUND_LINE_Y, 800, 3, col::PANEL_EDGE);
  txt::draw(20, 22, "TAP: JUMP   HOLD: EXIT", font_assets::SMALL, col::MUTED);
  prevDrawY = drawY();
  compose(DINO_X, prevDrawY, DINO_X + DINO_W, GROUND);
  drawScore();
  display_mark_dirty();
  display_flush_if_dirty();
}

void dino_update(ButtonEvent btn, uint32_t now) {
  if (dead) {
    if (btn == ButtonEvent::PRESSED && now - deadAt >= RETRY_LOCKOUT_MS) dino_start(now);
    return;
  }

  // ---- Input + physics ----
  if (btn == ButtonEvent::PRESSED && onGround) { vy = JUMP_V; onGround = false; }
  if (!onGround) {
    vy += GRAVITY;
    dinoY += vy;
    if (dinoY >= GROUND - DINO_H) { dinoY = GROUND - DINO_H; vy = 0; onGround = true; }
  }

  speed += SPEED_GAIN;
  if (speed > MAX_SPEED) speed = MAX_SPEED;
  distance += speed;
  score = (int)(distance / 15.0f);
  frame++;

  // ---- Cones: move, retire, spawn ----
  float rightmost = -1000;
  for (Cone &c : cones) {
    if (!c.active) continue;
    c.prevX = c.x;
    c.x -= speed;
    if (c.x + c.count * CONE_W > rightmost) rightmost = c.x + c.count * CONE_W;
  }
  if (rightmost < 800 - nextGap) spawnCone();

  // ---- Redraw only what moved ----
  for (Cone &c : cones) {
    if (!c.active) continue;
    const int w = c.count * CONE_W;
    compose((int)c.x, CONE_Y, (int)c.prevX + w + 1, GROUND);
    if (c.x + w < 0) c.active = false;
  }
  const int y = drawY();
  const int top = y < prevDrawY ? y : prevDrawY;
  const int bottom = (y > prevDrawY ? y : prevDrawY) + DINO_H;
  compose(DINO_X, top, DINO_X + DINO_W, bottom);
  prevDrawY = y;
  if (score != shownScore && frame % 3 == 0) drawScore();

  // ---- Crash? ----
  for (const Cone &c : cones) {
    if (c.active && hit(c)) {
      dead = true;
      deadAt = now;
      if (score > best) { best = score; saveBest(); }
      drawScore();
      centerLine(96, "GAME OVER", font_assets::LABEL, col::RED_EDGE);
      centerLine(130, "TAP: RETRY   HOLD: EXIT", font_assets::SMALL, col::MUTED);
      break;
    }
  }
  display_flush_if_dirty();
}
