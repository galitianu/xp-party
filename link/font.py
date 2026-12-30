"""Makes src/font.h: printable ASCII, 40 px high, 8-bit coverage."""
from PIL import Image, ImageDraw, ImageFont
f=ImageFont.truetype('/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf',34); d=[]; at=[0]; ws=[]
for c in range(32,127):
    w=max(1,round(f.getlength(chr(c)))); im=Image.new('L',(w,40)); ImageDraw.Draw(im).text((0,1),chr(c),font=f,fill=255); d+=list(im.tobytes()); ws.append(w); at.append(len(d))
open('src/font.h','w').write('/* made by link/font.py from Liberation Sans Bold, SIL Open Font License 1.1, see THIRD-PARTY.txt */\n#define FH 40\nstatic const unsigned char fw_[95]={%s};\nstatic const int fat_[96]={%s};\nstatic const unsigned char fpx_[]={%s};\n'%(','.join(map(str,ws)),','.join(map(str,at)),','.join(map(str,d))))
