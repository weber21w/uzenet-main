#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import hashlib,re,json
R=Path(__file__).resolve().parents[1]
KEY=(228,0,255)

def pixsha(path):
    return hashlib.sha256(Image.open(path).convert('RGBA').tobytes()).hexdigest()

# Exact latest user-provided IGLOO art and mask.
d=R/'data/graphics/map2'
assert pixsha(d/'igloo_bg.png')=='eea54b4498b10da41315d3de5eb2b3f945d90c4b9a575dceeac9dad3353116eb'
assert pixsha(d/'foreground.png')=='400350db77f32da800e970403123265ca805d78751c191a02e5e5e7c9e7c845c'
bg=Image.open(d/'igloo_bg.png').convert('RGB')
fg=Image.open(d/'foreground.png').convert('RGB')
nonempty=[]; unique=set()
for ty in range(6):
    for tx in range(6):
        rows=[]
        for y in range(8):
            row=0
            for x in range(8):
                p=fg.getpixel((tx*8+x,ty*8+y))
                if p!=KEY:
                    assert p==bg.getpixel((tx*8+x,ty*8+y))
                    row|=0x80>>x
            rows.append(row)
        if any(rows):
            nonempty.append(ty*6+tx); unique.add(tuple(rows))
assert len(nonempty)==24 and len(unique)==15
inc=(d/'foreground.inc').read_text()
assert inc.count('/* mask ')==15
m=re.search(r'IglooFgMaskIndex\[36\].*?\{(.*?)\};',inc,re.S); assert m
vals=[int(x) for x in re.findall(r'\b\d+\b',m.group(1))]
assert len(vals)==36 and sum(v!=255 for v in vals)==24
man=json.loads((R/'data/graphics/graphics_manifest.json').read_text())
assert man['maps']['2']['foreground_masks']==15

logic=(R/'logic.h').read_text(); mp=(d/'map.inc').read_text(); vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
for s in ('MAP12_IGLOO1_DRAW_Y 8','MAP12_IGLOO1_LOGIC_Y 8','MAP12_IGLOO2_DRAW_Y 12','MAP12_IGLOO2_LOGIC_Y 12'):
    assert s in logic
assert '6,8,' in mp and '18,12,' in mp
assert 'unsigned char by=g?12:8;' in vm
assert 'MaskIglooRamTile(r,visual,mask);' in vm

sp=(R/'data/graphics/map27/igloo_defs.inc').read_text()
assert '#define MAP27_IGLOO1_DRAW_Y 4' in sp
assert '#define MAP27_IGLOO2_DRAW_Y 8' in sp

# Manual compositor publishes RAM IDs while blitting, restores afterward, and
# both entry loops defensively restore again before their next logical frame.
ps=vm[vm.index('void ProcessSprites()'):vm.index('void VideoModeVsync()')]
assert 'vram[ramPtr]=free_tile_index;' in ps
assert 'RestoreBackground();' in ps
for fn in ('main.c','MegaBomber.c'):
    text=(R/fn).read_text()
    assert 'RestoreBackground();\n      manual_sprite_processing=0;' in text
print('PASS: latest IGLOO art/mask is exact; 24 foreground cells deduplicate to 15 masks; IGLOO Y=8/12, SOUTH POLE Y=4/8; blit-time RAM indices are restored before the next logical frame')
