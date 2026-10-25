#include "ui/secret_image.h"
#include "board/display.h"
#include "ui/theme.h"
#include "ui/widgets/text.h"

#if __has_include("ui/secret_image_data.h")
#include "ui/secret_image_data.h"
#define HAVE_SECRET_IMAGE 1
#else
#define HAVE_SECRET_IMAGE 0
#endif

#if __has_include("ui/pork_image_data.h")
#include "ui/pork_image_data.h"
#define HAVE_PORK_IMAGE 1
#else
#define HAVE_PORK_IMAGE 0
#endif

namespace {
// The images live in flash (memory-mapped), so they are copied straight into the
// framebuffer without a RAM copy. The converter pads each one to exactly 800x480.
void showPhoto(const uint16_t* data, int w, int h) {
  if (data) {
    gfx->draw16bitRGBBitmap(0, 0, const_cast<uint16_t*>(data), w, h);
  } else {
    gfx->fillScreen(0x0000);
    txt::center(400, 228, "NO IMAGE YET", font_assets::LABEL, col::MUTED);
  }
  display_mark_dirty();
  display_flush_if_dirty();
}
}  // namespace

void secret_image_show() {
#if HAVE_SECRET_IMAGE
  showPhoto(secret_image_asset::DATA, secret_image_asset::WIDTH, secret_image_asset::HEIGHT);
#else
  showPhoto(nullptr, 0, 0);
#endif
}

void pork_image_show() {
#if HAVE_PORK_IMAGE
  showPhoto(pork_image_asset::DATA, pork_image_asset::WIDTH, pork_image_asset::HEIGHT);
#else
  showPhoto(nullptr, 0, 0);
#endif
}
