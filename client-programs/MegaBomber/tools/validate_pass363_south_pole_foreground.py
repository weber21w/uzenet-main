#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import hashlib,re
R=Path(__file__).resolve().parents[1]
D=R/'data/graphics/map27'
KEY=(228,0,255)
fg=Image.open(D/'foreground.png').convert('RGB')
bg=Image.open(D/'igloo_bg.png').convert('RGB')
assert fg.size==(48,64) and bg.size==(48,64)
sha=hashlib.sha256(Image.open(D/'foreground.png').convert('RGBA').tobytes()).hexdigest()
assert sha=='b9b017daf3e9e5bbe8fb2028100fcad580a3507bfbbecce85fea98bd277107c1',sha
nonempty=[]; unique=set(); walk=[]
for ty in range(8):
    for tx in range(6):
        rows=[]
        for y in range(8):
            row=0
            for x in range(8):
                p=fg.getpixel((tx*8+x,ty*8+y))
                if p!=KEY:
                    assert p==bg.getpixel((tx*8+x,ty*8+y)),(tx,ty,x,y)
                    row|=0x80>>x
            rows.append(row)
        if any(rows):
            nonempty.append((tx,ty)); unique.add(tuple(rows))
            solid=((ty>>1) in (1,3) and (tx>>1) in (0,2))
            if not solid: walk.append((tx,ty))
assert len(nonempty)==26 and len(unique)==19
assert len(walk)==22
packed=[(y<<4)|x for x,y in walk]
assert packed==[0x10,0x11,0x12,0x13,0x14,0x15,0x22,0x23,0x32,0x33,0x40,0x41,0x42,0x43,0x44,0x45,0x50,0x51,0x52,0x53,0x54,0x55]
inc=(D/'foreground.inc').read_text()
assert inc.count('/* mask ')==19
im=(D/'igloo_map.inc').read_text()
m=re.search(r'SouthFgMaskIndex\[48\].*?\{(.*?)\};',im,re.S); assert m
vals=[int(x) for x in re.findall(r'\b\d+\b',m.group(1))]
assert len(vals)==48 and sum(v!=255 for v in vals)==26
defs=(D/'igloo_defs.inc').read_text()
assert '#define MAP27_IGLOO1_DRAW_Y 4' in defs
assert '#define MAP27_IGLOO2_DRAW_Y 8' in defs
print('PASS: SOUTH POLE uses the latest 48x64 foreground mask; 26 foreground cells deduplicate to 19 masks, with the existing 22-cell walkable overlay list unchanged')
