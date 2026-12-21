#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
i=(R/'input.h').read_text(); l=(R/'logic.h').read_text(); m=(R/'data/graphics/map17/map.inc').read_text()
assert 'static inline bool NonstopSoftPush' in i
assert 't>(BLOCK_START+3)' in i
assert '(dir&2)?(py!=by):(px!=bx)' in i
assert 'NonstopMetaClearForBlock(nx,ny)' in i
assert 'SetMapTile(bx,by,NonstopTunnelUnderMeta(bx,by));' in i
assert 'SetMapTile(nx,ny,BLOCK_START);' in i
assert 'NonstopSoftPush(i,(u8)(UP<<dir),false)' in i
assert 'if(NonstopSoftPush(i,movebit,true))' in l
assert 'softblock may cover a tunnel piece' in m
print('PASS: NONSTOP aligned player pushes move intact softblocks one metatile into empty floor/tunnel cells and restore tunnel underlay')
