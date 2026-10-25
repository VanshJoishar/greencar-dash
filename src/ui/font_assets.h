#pragma once
#include <Arduino.h>
// Pre-rasterized glyph masks for crisp text. No font file required at runtime.
namespace font_assets {
struct Glyph { uint32_t offset; uint8_t width; };
struct Font { const uint8_t *bits; const Glyph *glyph; uint8_t height; uint8_t spacing; const char* charset; };
extern const Font SMALL;
extern const Font LABEL;
extern const Font NUMBER;
extern const Font MINI;
extern const Font HERO;
}
