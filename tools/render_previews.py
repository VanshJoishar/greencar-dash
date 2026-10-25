#!/usr/bin/env python3
"""Pixel-aligned SCREEN PREVIEW for GreenCar V2.
Uses the exact packed firmware font glyphs and canonical JSON layout.
The RGB565 palette is reproduced. Rounded-rectangle corner rasterization may
vary slightly between Pillow and Arduino_GFX; NOT a hardware screen capture.
"""
import json,re
from pathlib import Path
from PIL import Image,ImageDraw
root=Path(__file__).resolve().parents[1]
out=root/'docs';out.mkdir(exist_ok=True)
layout=json.loads((root/'src/ui/layout.json').read_text())
font_source=(root/'src/ui/font_assets.cpp').read_text()
chars={'SMALL':' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.%/-:+?', 'LABEL':' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.%/-:+?', 'NUMBER':' 0123456789.-KM','MINI':' 0123456789.-KM','HERO':' 0123456789.-KM'}
fonts={}
for name in chars:
    bits=[int(x) for x in re.findall(r'\d+', re.search(rf'static const uint8_t {name}_BITS\[\] PROGMEM = \{{(.*?)\}};',font_source,re.S).group(1))]
    pairs=[tuple(map(int,m)) for m in re.findall(r'\{(\d+),(\d+)\}',re.search(rf'static const Glyph {name}_GLYPHS\[\] PROGMEM = \{{(.*?)\}};',font_source,re.S).group(1))]
    height=int(re.search(rf'const Font {name} = \{{{name}_BITS, {name}_GLYPHS, (\d+),',font_source).group(1))
    fonts[name]=(bits,pairs,height)
raw={'BG':(5,7,10),'PANEL':(17,21,28),'PANEL_EDGE':(40,46,57),'FG':(244,247,252),'MUTED':(149,161,177),'SOFT':(85,95,112),'ACCENT':(55,194,226),'AMBER':(143,77,13),'AMBER_EDGE':(242,159,56),'RED':(194,23,41),'RED_EDGE':(255,76,83),'GREEN':(52,219,155)}
# Convert to RGB565 -> display's approximate 888 pixel values.
quant=lambda c: (((c[0]>>3)*255)//31,((c[1]>>2)*255)//63,((c[2]>>3)*255)//31)
C={k:quant(v) for k,v in raw.items()}

def fontwidth(string,font):
 _,pairs,_=fonts[font]
 return sum(pairs[chars[font].find(ch) if ch in chars[font] else 0][1]+1 for ch in string)-1 if string else 0

def text(x,y,s,font='SMALL',fg='FG',align='left'):
 if align=='right':x-=fontwidth(s,font)
 if align=='center':x-=fontwidth(s,font)//2
 bits,pairs,height=fonts[font]
 for ch in s:
    off,w=pairs[chars[font].find(ch) if ch in chars[font] else 0]
    # Same binary font mask per glyph as C++ runtime.
    for iy in range(height):
        ix=0
        while ix<w:
            pos=iy*w+ix
            if not(bits[off+(pos>>3)] & (0x80>>(pos&7))):ix+=1;continue
            start=ix
            while ix<w:
                pos=iy*w+ix
                if not(bits[off+(pos>>3)] & (0x80>>(pos&7))):break
                ix+=1
            D.line((x+start,y+iy,x+ix-1,y+iy),fill=C[fg])
    x+=w+1

def panel(rect,label,unit,value,fmt='NUMBER',alert='NORMAL',flash=True):
 x,y,w,h=rect
 bg='PANEL';edge='PANEL_EDGE'
 if alert=='WARNING':bg,edge='AMBER','AMBER_EDGE'
 if alert=='CRITICAL':bg,edge=('RED' if flash else 'PANEL'),'RED_EDGE'
 D.rounded_rectangle((x,y,x+w-1,y+h-1),radius=11,fill=C[bg],outline=C[edge],width=1)
 text(x+13,y+7,label,'SMALL','FG')
 if unit:text(x+w-13,y+7,unit,'SMALL','MUTED','right')
 hfont=fonts[fmt][2]
 text(x+w//2,y+h-hfont-7,str(value),fmt,'FG','center')

def footer(page='RACE',online=True,alarm=None):
 D.line((16,444,783,444),fill=C['PANEL_EDGE'])
 for i in range(3):
    x=378+i*22
    D.ellipse((x-5,462-5,x+5,462+5),fill=C['FG'] if i==['RACE','ENGINE','DIAG'].index(page) else C['PANEL_EDGE'])
 D.ellipse((21,456,33,468),fill=C['GREEN'] if online else C['RED_EDGE'])
 text(43,448,'ECU ONLINE' if online else 'NO ECU DATA','SMALL','MUTED' if online else 'RED_EDGE')
 if alarm:text(200,448,alarm,'SMALL','RED_EDGE' if alarm=='CRITICAL ALERT' else 'AMBER_EDGE')
 text(782,448,page,'SMALL','MUTED','right')

def make():
 global I,D
 I=Image.new('RGB',(800,480),C['BG']);D=ImageDraw.Draw(I)

def save(name):
 I.save(out/name,optimize=True)
 print(out/name)

make()
# RACE screenshot, 7420 rpm, in the non-alert range.
rx,ry,rw,rh=layout['race']['bar']
for i in range(32):
    pitch=(rw+31)//32;x=rx+i*pitch;w=min(pitch-3,rx+rw-x)
    if w<=0:continue
    v='ACCENT' if i<round(7420*32/12000) else 'PANEL_EDGE'
    if ((i+1)*12000/32)>=9500 and i<round(7420*32/12000):v='RED_EDGE'
    D.rounded_rectangle((x,ry,x+w-1,ry+rh-1),radius=3,fill=C[v])
text(19,62,'RPM','LABEL','MUTED')
text(19,96,'7420','HERO')
for name,rect in layout['race']['right'].items():
 panel(rect,{'TPS':'THROTTLE','MAP':'MANIFOLD'}[name],{'TPS':'%','MAP':'KPA'}[name],{'TPS':'74','MAP':'82'}[name],fmt='MINI')
for name,rect in layout['race']['bottom'].items():
 label={'COOLANT':'COOLANT','AFR':'AFR','BATTERY':'BATTERY','INTAKE':'INTAKE'}[name]
 panel(rect,label,{'COOLANT':'C','AFR':'','BATTERY':'V','INTAKE':'C'}[name],{'COOLANT':'96','AFR':'13.1','BATTERY':'13.9','INTAKE':'39'}[name])
footer('RACE');save('v2_race.png')

make();text(19,19,'ENGINE DATA','LABEL')
engine=[('COOLANT','COOLANT','C','96'),('INTAKE','INTAKE','C','39'),('BATTERY','BATTERY','V','13.9'),('BARO','BARO','KPA','100'),('MAP','MANIFOLD','KPA','82'),('AFR','AFR','','13.1'),('ADVANCE','IGNITION','DEG','28.4'),('INJ_PW','INJ PW','MS','7.8')]
for id,label,unit,val in engine:panel(layout['engine']['tiles'][id],label,unit,val)
footer('ENGINE');save('v2_engine.png')

make();text(19,17,'CAN DIAGNOSTICS','LABEL');text(781,18,'500K / BASE 1512','SMALL','MUTED','right')
text(19,62,'ECU ONLINE','LABEL','GREEN');text(781,62,'RUNNING','LABEL','MUTED','right')
diag=[('RX_RATE','RX RATE','/S','245'),('RX_TOTAL','RX TOTAL','','1.2K'),('RX_ERRORS','RX ERR','','0'),('TX_ERRORS','TX ERR','','0'),('BUS_ERRORS','BUS ERR','','0'),('MISSED','MISSED','','0'),('UI_FPS','UI FPS','','49'),('FRAME_MS','FRAME','MS','12')]
for ident,lab,unit,val in diag:panel(layout['diag']['tiles'][ident],lab,unit,val,'MINI')
D.line((16,282,783,282),fill=C['PANEL_EDGE'])
for x,s in [(20,'CAN ID'),(155,'AGE'),(274,'COUNT'),(442,'DATA BYTES')]:text(x,283,s,'SMALL','MUTED')
for i,(id,age,count,data) in enumerate([('1512','9','620','00 1A 01 44 00 00 1D 00'),('1513','12','610','00 B4 00 00 00 93 00 00'),('1514','8','600','03 E8 03 35 02 DC 04 2A'),('1515','10','600','02 E4 00 8B 00 83 00 84')]):
 y=305+i*19
 text(20,y,id);text(155,y,age,'SMALL','MUTED');text(274,y,count,'SMALL','MUTED');text(442,y,data)
footer('DIAG');save('v2_diagnostics.png')

make();text(19,19,'ENGINE DATA','LABEL')
for ident,label,unit,val in engine:
 alert='CRITICAL' if ident in ('COOLANT','INTAKE','BATTERY') else 'NORMAL'
 if ident=='COOLANT':val='108'
 if ident=='INTAKE':val='63'
 if ident=='BATTERY':val='11.5'
 panel(layout['engine']['tiles'][ident],label,unit,val,alert=alert)
footer('ENGINE',alarm='CRITICAL ALERT');save('v2_alert_critical_on.png')

make();text(19,19,'ENGINE DATA','LABEL')
for ident,label,unit,val in engine:
 alert='CRITICAL' if ident in ('COOLANT','INTAKE','BATTERY') else 'NORMAL'
 if ident=='COOLANT':val='108'
 if ident=='INTAKE':val='63'
 if ident=='BATTERY':val='11.5'
 panel(layout['engine']['tiles'][ident],label,unit,val,alert=alert,flash=False)
footer('ENGINE',alarm='CRITICAL ALERT');save('v2_alert_critical_off.png')

