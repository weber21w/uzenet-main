#!/usr/bin/env python3
"""Share the gameplay font using Mode 3's existing split-table renderer."""
from pathlib import Path
import re
from rebuild_graphics import parse_gconvert_array

def compact_title(data):
    raw=bytes(parse_gconvert_array(data/'.gfx/title.gconvert.inc','TitleTiles')[:113*64])
    tiles=[]; remap=[]
    for at in range(0,len(raw),64):
        tile=raw[at:at+64]
        if tile not in tiles: tiles.append(tile)
        remap.append(tiles.index(tile))
    template=(data/'title.template.inc').read_text()
    m=re.search(r'const char TitleMap\[\] PROGMEM\s*=\s*\{(.*?)\};',template,re.S)
    text=re.sub(r'//[^\n]*|/\*.*?\*/','',m[1],flags=re.S)
    values=[int(v,0) for v in re.findall(r'0[xX][0-9a-fA-F]+|\d+',text)]
    assert len(values)==2+values[0]*values[1]
    values=values[:2]+[remap[v] for v in values[2:]]
    output=f'#define TITLEBLANK {remap[112]}\nconst char TitleTiles[] PROGMEM={{\n'
    for tile in tiles:
        for at in range(0,64,8):output+=','.join(f'0x{v:02x}' for v in tile[at:at+8])+',\n'
    output+='};\nconst char TitleMap[] PROGMEM={'+','.join(map(str,values))+'};\n'
    (data/'title.inc').write_text(output)
if __name__=='__main__':compact_title(Path(__file__).resolve().parents[1]/'data')
