#!/usr/bin/env python3
"""Losslessly run-length encode the largely empty gameplay background map."""
from pathlib import Path
import re

def compact_background(data):
    p=data/'graphics.inc';text=p.read_text()
    m=re.search(r'const char BGMap\[\] PROGMEM\s*=\s*\{(.*?)\};',text,re.S)
    if not m:return
    body=re.sub(r'//[^\n]*|/\*.*?\*/','',m[1],flags=re.S)
    values=[int(v,0) for v in re.findall(r'0[xX][0-9a-fA-F]+|\d+',body)]
    assert values[:2]==[32,28] and len(values)==898
    pairs=[]
    for value in values[2:]:
        if pairs and pairs[-1][1]==value and pairs[-1][0]<255:pairs[-1][0]+=1
        else:pairs.append([1,value])
    packed=[v for pair in pairs for v in pair]
    replacement='const uint8_t BGMapRle[] PROGMEM={'+','.join(map(str,packed))+'};'
    p.write_text(text[:m.start()]+replacement+text[m.end():])
if __name__=='__main__':compact_background(Path(__file__).resolve().parents[1]/'data')
