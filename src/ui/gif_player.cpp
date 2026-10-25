#include "ui/gif_player.h"
#include "board/display.h"
#include "ui/theme.h"
#include "ui/widgets/text.h"

#if __has_include("ui/gif_data.h")
#include "ui/gif_data.h"
#include <JPEGDEC.h>

namespace {
// Centred in the area above the menu dots (y 0..440).
constexpr int X0 = (800 - gif_asset::W) / 2;
constexpr int Y0 = (440 - gif_asset::H) / 2;

JPEGDEC jpeg;
int frame = 0;
uint32_t nextAt = 0;

int drawBlock(JPEGDRAW *p) {
  gfx->draw16bitRGBBitmap(X0 + p->x, Y0 + p->y, p->pPixels, p->iWidth, p->iHeight);
  return 1;
}

void drawFrame(int i) {
  const uint32_t start = gif_asset::OFFSET[i];
  const int size = (int)(gif_asset::OFFSET[i + 1] - start);
  if (jpeg.openFLASH(const_cast<uint8_t *>(gif_asset::JPEG + start), size, drawBlock)) {
    jpeg.setPixelType(RGB565_LITTLE_ENDIAN);
    jpeg.decode(0, 0, 0);
    jpeg.close();
  }
  display_mark_dirty();
  display_flush_if_dirty();
}
}  // namespace

void gif_player_start(uint32_t now) {
  frame = 0;
  drawFrame(frame);
  nextAt = now + gif_asset::DURATION_MS[frame];
}

void gif_player_update(uint32_t now) {
  if ((int32_t)(now - nextAt) < 0) return;
  frame = (frame + 1) % gif_asset::FRAMES;
  drawFrame(frame);
  nextAt += gif_asset::DURATION_MS[frame];
  if ((int32_t)(now - nextAt) > 500) nextAt = now + gif_asset::DURATION_MS[frame];  // fell behind: resync
}

#else
void gif_player_start(uint32_t) {
  txt::center(400, 200, "NO GIF YET", font_assets::LABEL, col::MUTED);
  display_mark_dirty();
  display_flush_if_dirty();
}
void gif_player_update(uint32_t) {}
#endif
