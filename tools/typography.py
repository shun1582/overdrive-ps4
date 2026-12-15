from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
for name,size,weight,w,h,prefix in [('font',21,550,28,30,'FONT'),('display_font',44,780,56,60,'DISPLAY'),('caption',16,680,24,24,'CAP')]:
 f=ImageFont.truetype('assets/Manrope.ttf',size)
 f.set_variation_by_axes([weight])
 adv=[];masks=[]
 for n in range(32,127):
  im=Image.new('L',(w,h))
  ImageDraw.Draw(im).text((1,0),chr(n),font=f,fill=255)
  adv.append(str(round(f.getlength(chr(n)))))
  masks.append('{'+','.join(map(str,im.tobytes()))+'}')
 Path('generated/'+name+'.h').write_text('// Manrope - licenses/Manrope-OFL.txt\n#pragma once\n'+f'static constexpr int {prefix}_W={w},{prefix}_H={h};\nstatic const unsigned char {prefix}_ADVANCE[]={{'+','.join(adv)+'};\nstatic const unsigned char '+prefix+f'_BITMAP[95][{w*h}]={{\n'+',\n'.join(masks)+'\n};\n')
