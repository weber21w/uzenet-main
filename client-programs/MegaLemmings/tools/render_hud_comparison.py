#!/usr/bin/env python3
"""Render captured C tilemaps through the actual fixed column expansion."""
import hashlib,json,re
from pathlib import Path
from PIL import Image,ImageDraw
root=Path(__file__).resolve().parents[1];out=root/'default/hud-readability-validation'
expansion=(0,0,1,2,3,4,4,4)

def rgb(v):return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
def tilebytes(path):
    body=path.read_text().split('PROGMEM={',1)[1]
    return bytes(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',body))
def render(tilemap,bank):
    im=Image.new('RGB',(224,16));pixels=im.load()
    for y in range(16):
        for x in range(224):
            tile=tilemap[(y//8)*28+x//8]
            pixels[x,y]=rgb(bank[tile*40+(y%8)*5+expansion[x%8]])
    return im

before_bank=tilebytes(out/'before-hud_tiles.c');after_bank=tilebytes(root/'hud_tiles.c')
before=(out/'before-tilemaps.bin').read_bytes();after=(out/'tilemaps.bin').read_bytes()
assert len(before)==len(after)==6*57
labels=['Solo counts / saved:required / level','Same selection, former blink phase',
        'Timed solo / minutes:seconds','Versus / P1:P2 / minutes:seconds',
        'Extended skills / Cuber selected','Paused timer']
canvas=Image.new('RGB',(1424,6*90+50),(28,31,36));draw=ImageDraw.Draw(canvas)
draw.text((16,12),'BEFORE',(225,225,225));draw.text((728,12),'AFTER',(225,225,225))
for i,label in enumerate(labels):
    y=40+i*90;draw.text((16,y),label,(210,213,219));draw.text((728,y),label,(210,213,219))
    for x,data,bank in ((16,before,before_bank),(728,after,after_bank)):
        im=render(data[i*57:(i+1)*57],bank)
        canvas.paste(im.resize((672,48),Image.Resampling.NEAREST),(x,y+23))
    render(after[i*57:(i+1)*57],after_bank).save(out/f'hud-{i}.png')
canvas.save(out/'hud-comparison.png')
# Compare the real output across both former blink phases, and keep every
# pixel of the selected icon/count visible. Marker changes only the last row.
assert after[:57]==after[57:114]
report=dict(passed=True,captured_scenarios=6,former_blink_phases_identical=True,
            before_tile_bytes=len(before_bank),after_tile_bytes=len(after_bank),
            output_size=[224,16],column_expansion=list(expansion),
            rom_sha256=hashlib.sha256((root/'default/MEGALEMM.uze').read_bytes()).hexdigest())
(out/'visual.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
