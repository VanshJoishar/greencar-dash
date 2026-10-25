#pragma once
#include <Arduino.h>
#include "ui/layout.h"
#include "ui/limits.h"
#include "ui/alarms.h"
#include "ui/font_assets.h"

enum class NumberFormat:uint8_t { INTEGER, DECIMAL_1, DECIMAL_2, COMPACT };
class Tile {
public:
 void init(layout::Rect r, const char* label, const char* unit, Channel ch,
           NumberFormat fmt=NumberFormat::INTEGER, bool compact=false);
 void drawStatic();
 void update(float v, bool valid, uint32_t now);
private:
 void drawPanel(uint16_t fill, uint16_t edge);
 layout::Rect _r{};
 const char *_label="", *_unit="";
 Channel _channel=Channel::RPM;
 NumberFormat _format=NumberFormat::INTEGER;
 bool _compact=false, _first=true;
 char _previous[28]{};
 uint16_t _previousFill=0xFFFF;
 uint16_t _previousEdge=0xFFFF;
 const font_assets::Font *_previousFont=nullptr;
 const font_assets::Font &valueFont() const;
};
