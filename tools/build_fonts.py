#!/usr/bin/env python3
"""Offline developer utility. Converts uppercase/numeric glyphs into RGB-panel-friendly
packed monochrome masks. The original font file is NOT packaged with this project.
Regenerate only if Inter is installed locally; the generated header is committed.
"""
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
import string
root=Path(__file__).resolve().parents[1]
font_file='/usr/share/fonts/opentype/inter/InterDisplay-Bold.otf'
chars=' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.%/-:+?'
font_defs=[('SMALL',15,chars),('LABEL',19,chars),('NUMBER',55,' 0123456789.-KM'),('MINI',37,' 0123456789.-KM'),('HERO',125,' 0123456789.-KM')]
hdr=['#pragma once','#include <Arduino.h>','// Pre-rasterized glyph masks for crisp text. No font file required at runtime.', 'namespace font_assets {','struct Glyph { uint32_t offset; uint8_t width; };','struct Font { const uint8_t *bits; const Glyph *glyph; uint8_t height; uint8_t spacing; const char* charset; };']
out=['#include "ui/font_assets.h"','// All glyphs are defined once here to avoid duplicated flash data.', 'namespace font_assets {']
for name,size,cc in font_defs:
 f=ImageFont.truetype(font_file,size)
 ascent,descent=f.getmetrics()
 # Fixed visible pixels per line. Allocate full logical ascender with enough bottom for descenders.
 height=ascent+descent
 # Pixel-accurate bitmap for each glyph. 8-bit row widths, packed MSB first.
 words=[];glyph=[];offset=0
 for ch in cc:
  advance=max(4,int(round(f.getlength(ch)))+2)
  advance=min(255,advance)
  im=Image.new('L',(advance,height),0)
  draw=ImageDraw.Draw(im)
  draw.text((1,ascent),ch,fill=255,font=f,anchor='ls',stroke_width=0)
  bitmap=[1 if im.getpixel((x,y))>=112 else 0 for y in range(height) for x in range(advance)]
  packed=[]
  for z in range(0,len(bitmap),8):
   val=0
   for bit_i in range(8):
    if z+bit_i<len(bitmap) and bitmap[z+bit_i]: val |=1 << (7-bit_i)
   packed.append(val)
  glyph.append((offset,advance));offset+=len(packed);words.extend(packed)
 out.append(f'static const uint8_t {name}_BITS[] PROGMEM = {{')
 for i in range(0,len(words),26):out.append('  '+','.join(map(str,words[i:i+26]))+',')
 out.append('};')
 out.append(f'static const Glyph {name}_GLYPHS[] PROGMEM = {{')
 for off,w in glyph:out.append(f'  {{{off},{w}}},')
 out.append('};')
 out.append(f'const Font {name} = {{{name}_BITS, {name}_GLYPHS, {height}, 1, "{cc}"}};')
 hdr.append(f'extern const Font {name};')
 print(name,size,'height',height,'bytes',len(words))
out.append('}')
hdr.append('}')
(root/'src/ui/font_assets.h').write_text('\n'.join(hdr)+'\n')
(root/'src/ui/font_assets.cpp').write_text('\n'.join(out)+'\n')
