#!/usr/bin/env python3
"""Verify the scaled logo packs losslessly and the background stays intact."""
from pathlib import Path
import re,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from rebuild_graphics import parse_gconvert_array
from compact_title import scaled_logo

def values(text,name):
    body=re.search(r'\b'+name+r'\[\][^=]*=\s*\{(.*?)\};',text,re.S)[1]
    body=re.sub(r'//[^\n]*|/\*.*?\*/','',body,flags=re.S)
    return [int(v,0) for v in re.findall(r'0[xX][0-9a-fA-F]+|\d+',body)]
data=ROOT/'data';packed=values((data/'graphics.inc').read_text(),'BGMapRle')
expected=values((data/'graphics.template.inc').read_text(),'BGMap')[2:]
actual=[tile for count,tile in zip(packed[::2],packed[1::2]) for _ in range(count)]
assert actual==expected and len(actual)==896
assert all(actual[y*32+x]==13 for y in range(7,27) for x in range(1,31))
text=(data/'title.inc').read_text();tiles=bytes(values(text,'TitleTiles'))
width,height,expected=scaled_logo(data)
newMap=values(text,'TitleMap');assert newMap[:2]==[width//8,height//8]==[22,3]
assert len(newMap)==2+newMap[0]*newMap[1]
unpacked=bytes(tiles[newMap[2+(y//8)*newMap[0]+x//8]*64+(y%8)*8+x%8]
               for y in range(height) for x in range(width))
assert unpacked==expected
assert all(unpacked[y*width+x]==0xf6 for y in range(height) for x in [0,1,2,3,width-4,width-3,width-2,width-1])
blank=int(re.search(r'#define TITLEBLANK (\d+)',text)[1])
assert tiles[blank*64:(blank+1)*64]==bytes([0xf6])*64
assert len(tiles)+len(newMap)<=4300
print('PASS: original logo at 3/4 scale packs losslessly onto uniform F6 paper; all 896 background tiles retained')
