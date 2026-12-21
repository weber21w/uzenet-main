"""Native font bitmaps: white ink, black outline, transparent surroundings."""
from pathlib import Path
from PIL import Image
import sys
R=Path(__file__).resolve().parents[1]
if '--generate' not in sys.argv:
    # Normal builds treat the production PNGs as persistent editable inputs.
    raw=bytearray()
    for name,width in (('win',80),('lose',96)):
        halves=[Image.open(R/f'resources/gfx/ending-{name}{i+1}.png').convert('RGBA') for i in range(2)]
        assert all(im.size==(width//2,8) for im in halves)
        for y in range(8):
            row=[]
            for x in range(width):
                color=halves[x//(width//2)].getpixel((x%(width//2),y))
                row.append(8 if color[3]<128 or color[:3]==(255,0,218) else 7 if color[:3]==(255,255,255) else 0)
            raw.extend((row[x]<<4)|row[x+1] for x in range(0,width,2))
    assert len(raw)==704
    (R/'data/ending-text.raw').write_bytes(raw)
    raise SystemExit(0)

# Explicit source-font regeneration overwrites the ending PNGs only.
font=Image.open(R/'reference/uzebox-font-8x8.png').convert('RGB')
raw=bytearray()
for name,text in [('win','Thanks big boy.'),('lose','Your end has come!')]:
    width=len(text)*16//3
    ink=set()
    for y in range(8):
        for x in range(width):
            original_x=x*3//2;tile=ord(text[original_x//8])-32
            if font.getpixel(((tile%16)*8+original_x%8,(tile//16)*8+y))==(255,255,255):
                ink.add((x,y))
    outline={(x+dx,y+dy) for x,y in ink for dx,dy in ((-1,0),(1,0),(0,-1),(0,1))}
    canvas=Image.new('RGBA',(width,8),(255,0,218,0))
    for y in range(8):
        row=[]
        for x in range(width):
            code=7 if (x,y) in ink else 0 if (x,y) in outline else 8
            row.append(code)
            if code!=8:canvas.putpixel((x,y),(255,255,255,255) if code==7 else (0,0,0,255))
        raw.extend((row[x]<<4)|row[x+1] for x in range(0,width,2))
    for i in range(2):canvas.crop((i*width//2,0,(i+1)*width//2,8)).save(R/f'resources/gfx/ending-{name}{i+1}.png')
assert len(raw)==704
(R/'data/ending-text.raw').write_bytes(raw)
