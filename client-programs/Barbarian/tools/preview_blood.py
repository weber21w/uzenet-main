"""Write a nearest-pixel before/after contact sheet for prepared blood masks."""
from pathlib import Path
import json,struct
from PIL import Image,ImageDraw
R=Path(__file__).resolve().parents[1]
meta=json.loads((R/'data/blood.json').read_text())
raw=(R/'reference/blood/pre-multirow.raw').read_bytes();before=[]
for frame in range(32):
    offset=meta['index_bytes']+struct.unpack_from('<H',raw,frame*2)[0]
    before.append([struct.unpack_from('<bBB',raw,offset+1+i*3) for i in range(raw[offset])])
after=meta['rectangles'][:32]
out=Image.new('RGB',(6*160,2*260),'#171b24');d=ImageDraw.Draw(out)
for row,(label,frames) in enumerate([('Before: horizontal streaks',before),('After: multi-row drops',after)]):
    d.text((8,row*260+5),label,fill='white')
    for col,frame in enumerate([1,3,5,7,9,11]):
        im=Image.new('RGB',(80,110),'#383d4b');p=ImageDraw.Draw(im)
        for run in frames[frame]:
            x,y,w=run[:3];h=run[3] if len(run)>3 else 1
            p.rectangle((x+32,y-24,x+32+w-1,y-24+h-1),fill='#e54040')
        out.paste(im.resize((160,220),Image.Resampling.NEAREST),(col*160,row*260+24))
        d.text((col*160+8,row*260+246),f'Tick {frame*6}',fill='white')
out.save(R/'build/blood-droplets-comparison.png')
