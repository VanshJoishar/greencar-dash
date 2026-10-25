#include "ui/easter_eggs.h"
#include "ui/secret_image.h"
#include "ui/easter_egg_data.h"
#include "ui/dino.h"
#include "ui/gif_player.h"
#include "ui/screensaver.h"
#include "ui/theme.h"
#include "board/display.h"

namespace {
// Menu order. Add a new item here and handle it in drawItem()/eggs_update().
enum Item : uint8_t { PHOTO, PORK, DANGER, VTEC, GIF, SCREENSAVER, DINO, ITEM_COUNT };

bool active = false;
bool playing = false;   // a game is running (locked in)
int current = 0;
int phase = -1;         // last drawn animation phase; -1 = needs a full draw

// Full-screen RLE image ((count, color) pairs), decoded one row at a time.
void drawRle(const uint16_t *data, size_t n) {
  uint16_t row[easter_egg_asset::WIDTH];
  size_t i = 0;
  uint16_t remaining = 0, color = 0;
  for (int y = 0; y < easter_egg_asset::HEIGHT; ++y) {
    int x = 0;
    while (x < easter_egg_asset::WIDTH) {
      if (remaining == 0) {
        if (i + 1 >= n) return;  // truncated data: stop rather than read past the end
        remaining = pgm_read_word(&data[i++]);
        color = pgm_read_word(&data[i++]);
        if (remaining == 0) return;
      }
      int take = easter_egg_asset::WIDTH - x;
      if (remaining < take) take = remaining;
      for (int k = 0; k < take; ++k) row[x + k] = color;
      x += take;
      remaining -= take;
    }
    gfx->draw16bitRGBBitmap(0, y, row, easter_egg_asset::WIDTH, 1);
  }
}

// Small position dots at the bottom so you can see where you are in the menu.
void drawDots() {
  const int x0 = 400 - (ITEM_COUNT - 1) * 11;   // centred for any number of items
  // Dark pill behind the dots so they stay visible on bright photos.
  gfx->fillRoundRect(x0 - 13, 466 - 11, (ITEM_COUNT - 1) * 22 + 26, 22, 11, col::BG);
  for (int i = 0; i < ITEM_COUNT; i++)
    gfx->fillCircle(x0 + i * 22, 466, 5, i == current ? col::FG : col::SOFT);
}

// Draw the current menu item when it is new or its animation phase changed.
void drawItem(uint32_t now) {
  // The screensaver animates every frame and covers the whole screen (no dots).
  if (current == SCREENSAVER) {
    if (phase < 0) { phase = 0; screensaver_start(now); }
    else screensaver_update(now);
    return;
  }
  // The GIF loops for as long as it is the selected item; only its own area is redrawn,
  // so the dots drawn on entry stay put.
  if (current == GIF) {
    if (phase < 0) {
      phase = 0;
      gfx->fillScreen(col::BG);
      drawDots();
      gif_player_start(now);
    } else {
      gif_player_update(now);
    }
    return;
  }
  int p = 0;
  if (current == DANGER) p = (now / 400) % 2;   // DANGER flashes every 400 ms
  if (p == phase) return;
  phase = p;
  switch (current) {
    case PHOTO:  secret_image_show(); break;
    case PORK:   pork_image_show(); break;
    case DANGER: p == 0 ? drawRle(easter_egg_asset::DANGER_ON, easter_egg_asset::DANGER_ON_LEN)
                        : drawRle(easter_egg_asset::DANGER_OFF, easter_egg_asset::DANGER_OFF_LEN);
                 break;
    case VTEC:   drawRle(easter_egg_asset::VTEC, easter_egg_asset::VTEC_LEN); break;
    case DINO:   drawRle(easter_egg_asset::DINO_TITLE, easter_egg_asset::DINO_TITLE_LEN);
                 dino_draw_title_overlay();
                 break;
  }
  drawDots();
  display_mark_dirty();
  display_flush_if_dirty();
}
}  // namespace

void eggs_enter(uint32_t now) {
  active = true;
  playing = false;
  current = PHOTO;
  phase = -1;
  drawItem(now);
}

bool eggs_active() { return active; }

void eggs_close() {
  active = false;
  playing = false;
  phase = -1;
}

bool eggs_update(ButtonEvent btn, uint32_t now) {
  if (playing) {
    if (btn == ButtonEvent::LONG_PRESS) {              // hold: back to the menu (game's title card)
      playing = false;
      phase = -1;
      drawItem(now);
      return false;
    }
    dino_update(btn, now);
    return false;
  }
  if (btn == ButtonEvent::SHORT_PRESS) {               // tap: next item
    current = (current + 1) % ITEM_COUNT;
    phase = -1;
  } else if (btn == ButtonEvent::LONG_PRESS) {         // hold: play, or leave
    if (current == DINO) {
      playing = true;
      dino_start(now);
      return false;
    }
    return true;
  }
  drawItem(now);
  return false;
}
