#include "ui/boot_logo.h"
#include "ui/boot_logo_data.h"
#include "board/display.h"
#include <Arduino.h>

void boot_logo_show(uint32_t duration_ms) {
  constexpr int16_t IMAGE_X = (800 - boot_logo_asset::WIDTH) / 2;
  constexpr int16_t IMAGE_Y = (480 - boot_logo_asset::HEIGHT) / 2;

  // Pure black: NO white card/panel and NO fade/animation.
  gfx->fillScreen(0x0000);

  // The PNG was alpha-composited onto black when converting to RGB565.
  // Only a single scanline (~738 bytes) is held in RAM at any time.
  uint16_t row[boot_logo_asset::WIDTH];
  size_t rleIndex = 0;
  uint16_t remaining = 0;
  uint16_t color = 0;

  for (int16_t y = 0; y < boot_logo_asset::HEIGHT; ++y) {
    int16_t x = 0;
    while (x < boot_logo_asset::WIDTH) {
      if (remaining == 0) {
        if (rleIndex + 1 >= sizeof(boot_logo_asset::DATA) /
                             sizeof(boot_logo_asset::DATA[0])) {
          Serial.println("[BOOT LOGO] RLE data truncated");
          return;
        }
        remaining = pgm_read_word(&boot_logo_asset::DATA[rleIndex++]);
        color = pgm_read_word(&boot_logo_asset::DATA[rleIndex++]);
        if (remaining == 0) {
          Serial.println("[BOOT LOGO] Invalid RLE run");
          return;
        }
      }
      const int16_t space = boot_logo_asset::WIDTH - x;
      const int16_t take = (remaining < static_cast<uint16_t>(space))
                               ? static_cast<int16_t>(remaining)
                               : space;
      for (int16_t i = 0; i < take; ++i) row[x + i] = color;
      x += take;
      remaining -= static_cast<uint16_t>(take);
    }
    gfx->draw16bitRGBBitmap(IMAGE_X, IMAGE_Y + y,
                            row, boot_logo_asset::WIDTH, 1);
  }

  display_mark_dirty();
  display_flush_if_dirty();
  delay(duration_ms);
}
