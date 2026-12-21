#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re
R=Path(__file__).resolve().parents[1]
md=R/'data/graphics/map17'
strip=Image.open(md/'leveltiles.png').convert('RGBA')
layout=Image.open(md/'tunnel_layout.png').convert('RGBA')
assert strip.size==(16,704),strip.size
assert layout.size==(240,176),layout.size
cells={strip.crop((0,i*16,16,(i+1)*16)).tobytes():i for i in range(44)}
raw=[]
for y in range(11):
    row=[]
    for x in range(15):
        k=layout.crop((x*16,y*16,(x+1)*16,(y+1)*16)).tobytes()
        assert k in cells,(x,y)
        row.append(cells[k])
    raw.append(row)
assert sum(v==36 for row in raw for v in row)==6
assert sum(36<=v<=43 for row in raw for v in row)==37
assert [(x,y) for y,row in enumerate(raw) for x,v in enumerate(row) if v==36]==[(2,2),(6,2),(12,2),(2,8),(8,8),(12,8)]
o=(md/'tileoffsets.inc').read_text(); m=(md/'map.inc').read_text(); inp=(R/'input.h').read_text(); lo=(R/'logic.h').read_text(); ren=(R/'render.h').read_text(); rb=(R/'tools/rebuild_extra_maps.py').read_text()
assert '#define NUM_SPECIAL_TILES 32' in o
for name,off in [('NONSTOP_ENTRANCE',0),('NONSTOP_TUNNEL_V',4),('NONSTOP_TUNNEL_H',8),('NONSTOP_TUNNEL_4WAY',12),('NONSTOP_TUNNEL_UR',16),('NONSTOP_TUNNEL_UL',20),('NONSTOP_TUNNEL_DR',24),('NONSTOP_TUNNEL_DL',28)]:
    assert f'#define {name}' in o and f'SPECIAL_START+{off}' in o
assert 'NONSTOP_TUNNEL_PIECE_COUNT 37' in m and 'NONSTOP_TUNNEL_COUNT 6' in m
assert 'NonstopTunnelUnderMeta' in inp and 'NonstopMetaClearForBlock' in inp
assert 'SetMapTile(bx,by,NonstopTunnelUnderMeta(bx,by));' in inp
for token in ('NonstopTunnelTryStart','NonstopTunnelPickDest','NonstopTunnelTickPlayer','NonstopTunnelRender','NONSTOP_TUNNEL_JUMP_FRAMES   32U'):
    assert token in lo,token
assert 'if(NonstopTunnelPlayerActive(t))' in ren
assert 'range(36,44)' in rb
print('PASS: NONSTOP new 44-cell tileset, exact tunnel layout/underlay, six random exits, jump-in/hide/jump-out travel, and pushable softblock restoration are wired')
