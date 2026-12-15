#!/usr/bin/env python3
"""Rasterize Inter at display size to avoid scaling small glyphs."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root=Path(__file__).resolve().parents[1]
font=ImageFont.truetype(str(root.parent/'inspection/overdrive-1.0.9/app/assets/Inter-Regular.ttf'),44)
rows=[];advances=[]
for code in range(32,127):
 im=Image.new('L',(56,60));ImageDraw.Draw(im).text((0,0),chr(code),font=font,fill=255)
 rows.append('{'+','.join(map(str,im.tobytes()))+'}');advances.append(str(round(font.getlength(chr(code)))))
(root/'generated/display_font.h').write_text('// Generated Inter; see licenses/Inter-LICENSE.txt\n#pragma once\nstatic const unsigned char DISPLAY_ADVANCE[]={'+','.join(advances)+'};\nstatic const unsigned char DISPLAY_BITMAP[95][3360]={\n'+',\n'.join(rows)+'\n};\n')
