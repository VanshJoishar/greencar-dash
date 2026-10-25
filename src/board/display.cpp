#include "display.h"
#include "ioexp.h"
#include "config.h"

Arduino_RGB_Display* gfx = nullptr;
static bool s_dirty = false;

void display_mark_dirty() { s_dirty = true; }

void display_flush_if_dirty() {
  if (s_dirty) {
    gfx->flush();      // write PSRAM framebuffer cache lines back so the LCD DMA sees them
    s_dirty = false;
  }
}

bool display_begin() {
  if (!ioexp_begin()) Serial.println("IO expander (CH422G) not found");

  // Reset sequence. INT is held LOW while touch reset is released so the GT911
  // picks I2C address 0x5D.
  uint8_t base = (1 << EXIO_SD_CS);
#if USB_SEL_HIGH
  base |= (1 << EXIO_USB_SEL);
#endif
  pinMode(TOUCH_INT_PIN, OUTPUT);
  digitalWrite(TOUCH_INT_PIN, LOW);
  ioexp_write(base);                                             // resets asserted, backlight off
  delay(20);
  ioexp_write(base | (1 << EXIO_LCD_RST) | (1 << EXIO_TP_RST));  // release resets
  delay(10);
  pinMode(TOUCH_INT_PIN, INPUT);
  delay(60);

  // RGB565 parallel panel, 800x480. Pins: Waveshare ESP32-S3-Touch-LCD-4.3.
  Arduino_ESP32RGBPanel* rgb = new Arduino_ESP32RGBPanel(
      5 /* DE */, 3 /* VSYNC */, 46 /* HSYNC */, 7 /* PCLK */,
      1 /* R3 */, 2 /* R4 */, 42 /* R5 */, 41 /* R6 */, 40 /* R7 */,
      39 /* G2 */, 0 /* G3 */, 45 /* G4 */, 48 /* G5 */, 47 /* G6 */, 21 /* G7 */,
      14 /* B3 */, 38 /* B4 */, 18 /* B5 */, 17 /* B6 */, 10 /* B7 */,
      0 /* hsync_polarity */, 8 /* hfp */, 4 /* hpw */, 8 /* hbp */,
      0 /* vsync_polarity */, 8 /* vfp */, 4 /* vpw */, 8 /* vbp */,
      1 /* pclk_active_neg */, LCD_PIXEL_CLOCK_HZ /* pclk Hz */
#if ESP_ARDUINO_VERSION_MAJOR >= 3
      // Core 3 / IDF 5 only: feed the panel from two small buffers in internal RAM
      // instead of straight from PSRAM, so drawing can't starve the LCD (sideways shifts).
      , false /* useBigEndian */, 0 /* de_idle_high */, 0 /* pclk_idle_high */,
      LCD_BOUNCE_BUFFER_PX
#endif
  );
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  Serial.printf("[LCD] Bounce buffers: 2 x %d px (%d KB internal RAM)\n", LCD_BOUNCE_BUFFER_PX,
                LCD_BOUNCE_BUFFER_PX * 2 * 2 / 1024);
#endif

  // auto_flush = false: we flush once per frame ourselves (faster).
  gfx = new Arduino_RGB_Display(SCREEN_W, SCREEN_H, rgb, 0, false);
  if (!gfx->begin()) {
    Serial.println("gfx->begin() failed");
    return false;
  }
  gfx->fillScreen(0x0000);
  gfx->flush();

  ioexp_set(EXIO_LCD_BL, true);                                  // backlight on
  return true;
}
