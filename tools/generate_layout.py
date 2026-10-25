#!/usr/bin/env python3
"""Regenerate C++ screen rectangles from src/ui/layout.json. Preview reads same JSON."""
import json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
data=json.loads((root/'src/ui/layout.json').read_text())
rows=['#pragma once','// AUTO-GENERATED from src/ui/layout.json. Do not edit directly.', 'namespace layout {','struct Rect { int x,y,w,h; };']
for name,rect in data['race']['right'].items():
    rows.append('constexpr Rect RACE_'+name+' = {'+','.join(map(str,rect))+'};')
for name,rect in data['race']['bottom'].items():
    rows.append('constexpr Rect RACE_'+name+' = {'+','.join(map(str,rect))+'};')
for name,rect in data['engine']['tiles'].items():
    rows.append('constexpr Rect ENGINE_'+name+' = {'+','.join(map(str,rect))+'};')
for name,rect in data['diag']['tiles'].items():
    rows.append('constexpr Rect DIAG_'+name+' = {'+','.join(map(str,rect))+'};')
rows.append('}')
(root/'src/ui/layout.h').write_text('\n'.join(rows)+'\n')
