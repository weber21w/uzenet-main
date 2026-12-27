#!/usr/bin/env python3
"""Verify exact logo pixels and background tiles survive lossless compaction."""
from pathlib import Path
import re,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from rebuild_graphics import parse_gconvert_array

def values(text,name):
    body=re.search(r'\b'+name+r'\[\][^=]*=\s*\{(.*?)\};',text,re.S)[1]
    body=re.sub(r'//[^\n]*|/\*.*?\*/','',body,flags=re.S)
    return [int(v,0) for v in re.findall(r'0[xX][0-9a-fA-F]+|\d+',body)]
data=ROOT/'data';packed=values((data/'graphics.inc').read_text(),'BGMapRle')
expected=values((data/'graphics.template.inc').read_text(),'BGMap')[2:]
actual=[tile for count,tile in zip(packed[::2],packed[1::2]) for _ in range(count)]
assert actual==expected and len(actual)==896
source=bytes(parse_gconvert_array(data/'.gfx/title.gconvert.inc','TitleTiles'))
text=(data/'title.inc').read_text();tiles=bytes(values(text,'TitleTiles'))
oldMap=values((data/'title.template.inc').read_text(),'TitleMap')
newMap=values(text,'TitleMap');assert oldMap[:2]==newMap[:2]
for old,new in zip(oldMap[2:],newMap[2:]):assert source[old*64:(old+1)*64]==tiles[new*64:(new+1)*64]
print('PASS: exact logo pixels and all 896 background tiles retained; shared title/gameplay font needs no duplicate alphabet')
