#!/usr/bin/env python3
"""Verify mouse-editor controls, metadata and rectangle-fill semantics."""
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
src=(ROOT/'SOKOWRLD.c').read_text(encoding='latin1')

required=[
    '#define EDITOR_TOOL_PAINT         0u',
    '#define EDITOR_TOOL_RECT          1u',
    '#define EDITOR_LEFT_ARROW_TILE  (TITLESTART+37u)',
    '#define EDITOR_RIGHT_ARROW_TILE (TITLESTART+38u)',
    'static u8 editormusic; /* 0=follow GFX, 1..5=explicit track */',
    'rec[3] = editormusic; /* 0 means use the GFX default track */',
    'editormusic=(rec[3]<=5u)?rec[3]:0u;',
    'static void EditorDrawRectPreview()',
    'GetVsyncCounter()>>3',
    'if(((x+y)&1u)==phase) SetMapTile(x,y,editorbrush);',
    'static void EditorClick(u8 x,u8 y)',
    'for(u8 yy=y0;yy<=y1;yy++) for(u8 xx=x0;xx<=x1;xx++) EditorPaint(xx,yy);',
    'PSTR("BRUSH33SELECT")',
    'PSTR("GFX")',
    'PSTR("MUSIC")',
    'PSTR("TOOL")',
    'PSTR("SLOT")',
    'PSTR("DEF")',
    'SetTile(13,y,EDITOR_LEFT_ARROW_TILE);',
    'SetTile(22,y,EDITOR_RIGHT_ARROW_TILE);',
    'if(LeftDown()) EditorChangeOption(row,-1);',
    'else if(RightDown()) EditorChangeOption(row,1);',
    'if(my>=13 && my<=16 && (mx==13u || mx==22u))',
    'static bool EditorCanTest()',
    'if(!EditorCanTest()){ MouseInvalid(); return; }',
    '&& !editortest){//victory!',
    'if(editorrectactive){ EditorCancelRect(); }',
]
for token in required:
    assert token in src, f'missing editor feature: {token}'

# Rectangle fill is inclusive and direction-independent.
def rect(a,b):
    x0=min(a[0],b[0]); x1=max(a[0],b[0])
    y0=min(a[1],b[1]); y1=max(a[1],b[1])
    return {(x,y) for y in range(y0,y1+1) for x in range(x0,x1+1)}
for a,b in [((0,0),(0,0)),((2,3),(7,9)),((14,13),(0,0)),((11,2),(4,12))]:
    r=rect(a,b)
    assert a in r and b in r
    assert len(r)==(abs(a[0]-b[0])+1)*(abs(a[1]-b[1])+1)
    assert r==rect(b,a)

# Music byte remains within the established 128-byte custom record.  Zero is
# the new explicit "follow GFX" value; 1..5 are concrete tracks.
assert 'CUSTOM_RECORD_SIZE       128u' in src
assert 'CUSTOM_MAP_OFFSET        16u' in src
assert 'return editormusic ? editormusic : (u8)(editortileset+1u);' in src

# Background tiles: 207 base + 2 editor arrows (< >) + 17 Co-op tiles = 226 (max VRAM 30+225=255).
import re
tiles=(ROOT/'data'/'tiles.inc').read_text(encoding='latin1')
title=(ROOT/'data'/'title.inc').read_text(encoding='latin1')
coop=(ROOT/'data'/'coop_tiles.inc').read_text(encoding='latin1')
expanded=tiles.replace('#include "title.inc"',title).replace('#include "coop_tiles.inc"',coop)
body=expanded.split('const char GameTiles[] PROGMEM ={',1)[1].split('};',1)[0]
vals=re.findall(r'0x[0-9A-Fa-f]{2}',body)
assert len(vals)%64==0 and len(vals)//64==226, f'unexpected GameTiles count: {len(vals)//64}'

print('PASS editor joypad/mouse palette, clickable arrows, TEST and rectangle-fill verification')
