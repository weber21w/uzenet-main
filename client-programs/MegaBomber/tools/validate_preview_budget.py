#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re
ROOT=Path(__file__).resolve().parents[1]
W=H=14
RAM=36
UI_MAX=10
SLOT=2560
PREVIEW_COUNT=int(re.search(r'#define\s+PREVIEW_COUNT\s+(\d+)',(ROOT/'previewstream.h').read_text()).group(1))

def tile_count(path):
    im=Image.open(path).convert('RGB')
    assert im.size==(112,112), (path,im.size)
    tiles=[]
    for ty in range(14):
        for tx in range(14):
            tiles.append(tuple(im.crop((tx*8,ty*8,tx*8+8,ty*8+8)).getdata()))
    return len(set(tiles))

s=(ROOT/'data'/'strings.inc').read_text()
# Packed NUL-separated map-name pool (pass82). Extract its adjacent C string
# literals; keep this check tied to the current preview count.
body=re.search(r'const char levelNames\[\] PROGMEM =\s*(.*?);\s*const unsigned char levelNameOffset',s,re.S).group(1)
names=[]
for raw in re.findall(r'"([A-Z0-9 \\0]+)"',body):
    names.extend(n for n in raw.split(r'\0') if n)
assert len(names)==PREVIEW_COUNT,names
for n in names:
    used=set(n.replace(' ',''))
    assert len(used)<=UI_MAX,(n,len(used),sorted(used))

counts=[]
for i,n in enumerate(names):
    c=tile_count(ROOT/'data'/'previews'/f'preview{i}.png')
    glyphs=len(set(n.replace(' ','')))
    # PreviewDrawText allocates only distinct glyphs and starts immediately
    # after the art tiles. This permits a stage with fewer than ten distinct
    # letters to use more than the conservative 26-art baseline.
    assert c+glyphs<=RAM,(i,n,c,glyphs,RAM)
    size=8+c*64+W*H
    assert size<=SLOT-16,(i,c,size,SLOT-16)
    counts.append(c)

assert counts[5]==30, counts[5]
assert counts[4]==24 and counts[6]==22
print(f'PASS: stage-name row needs at most {UI_MAX} unique glyph RAM tiles; generic previews may use all {RAM-UI_MAX} conservative art slots')
print(f'PASS: manual preview5 uses 30 art tiles + 5 SANDMAN glyph tiles = 35/{RAM}')
print(f'PASS: all preview payloads fit the {SLOT}-byte SPI slots with 16-byte metadata tails')
