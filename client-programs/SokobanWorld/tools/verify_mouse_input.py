#!/usr/bin/env python3
"""Static/protocol/path checks for Sokoban World's UzeVBP mouse backend."""
from pathlib import Path
from collections import deque
import random

ROOT = Path(__file__).resolve().parents[1]
src = (ROOT / 'SOKOWRLD.c').read_text(encoding='latin1')
make = (ROOT / 'default' / 'Makefile').read_text(encoding='latin1')

required = [
    'if((p1|p2) & MOUSE_SIGNATURE)',
    '#define MOUSE_LEFT_MASK      0x0100u',
    '#define MOUSE_RIGHT_MASK     0x0200u',
    '#define Wait200nsMouse() asm volatile("lpm\\n\\tlpm\\n\\t")',
    'for(i=0;i<9;i++) Wait200nsMouse();',
    'for(u8 j=0;j<34;j++) Wait200nsMouse();',
    'mousedx = MouseSignedMagnitude((u8)ew);',
    'mousedy = MouseSignedMagnitude((u8)(ew>>8));',
    'if(!(p1 & MOUSE_SIGNATURE)) padstate |= p1;',
    'if(!(p2 & MOUSE_SIGNATURE)) padstate |= p2;',
    'u16 realpad = padstate;',
    'padstate = realpad | mousebits;',
]
for token in required:
    assert token in src, f'missing mouse protocol/timing token: {token}'
assert '#define MOUSE_SIGNATURE' not in src, 'use kernel MOUSE_SIGNATURE; do not shadow it'
assert '-DCONTROLLERS_VSYNC_READ=0' in make
assert 'SNES_MOUSE' not in make
assert src.count('for(i=0;i<9;i++) Wait200nsMouse();') == 2, 'expected latch and inter-word 9x delays'


# Single-player logical input merges non-mouse reports from both physical ports.
MOUSE_SIG=0x8000
def merge_pads(p1,p2):
    out=0
    if not (p1 & MOUSE_SIG): out |= p1
    if not (p2 & MOUSE_SIG): out |= p2
    return out
assert merge_pads(0x0010,0)==0x0010          # P1 joypad
assert merge_pads(0,0x0020)==0x0020          # P2 joypad
assert merge_pads(0x0010,0x0020)==0x0030     # both joypads
assert merge_pads(0x0010,MOUSE_SIG)==0x0010  # P1 pad + P2 mouse
assert merge_pads(MOUSE_SIG,0x0020)==0x0020  # P1 mouse + P2 pad
assert 'padstate = 0;\n\t\t/* Mouse motion' not in src, 'mouse GUI path must not discard real joypad state'

# The automatic route must treat boxes as solid, and box clicks must bypass BFS.
assert 'if(IsBlock(t)){' in src
assert 'if(IsSolid(t)){ MouseInvalid(); return; }' in src
assert 'IsSolid(GetMapTile(nx,ny))' in src
assert src.index('if(IsBlock(t)){') < src.index('if(!MouseBuildPath(tx,ty)) MouseInvalid();')
assert '#define MOUSE_ROUTE_BYTES     ((LEVELSIZE+3u)/4u)' in src
assert 'u8 packed = ram_tiles[MOUSE_PATH_QUEUE_OFF + (pos>>2)];' in src

W, H = 15, 14
DIRS = [(0,-1),(0,1),(-1,0),(1,0)]

def c_style_path(blocked, start, dest):
    parent = [-1] * (W*H)
    q = deque([start])
    parent[start[1]*W+start[0]] = 4
    while q and parent[dest[1]*W+dest[0]] == -1:
        cx, cy = q.popleft()
        for d,(dx,dy) in enumerate(DIRS):
            nx, ny = cx+dx, cy+dy
            if not (0 <= nx < W and 0 <= ny < H):
                continue
            ni = ny*W+nx
            if parent[ni] != -1 or (nx,ny) in blocked:
                continue
            parent[ni] = d
            q.append((nx,ny))
            if (nx,ny) == dest:
                break
    di = dest[1]*W+dest[0]
    if parent[di] == -1:
        return None
    cur = di
    out = []
    si = start[1]*W+start[0]
    while cur != si:
        d = parent[cur]
        out.append(d)
        if d == 0: cur += W
        elif d == 1: cur -= W
        elif d == 2: cur += 1
        else: cur -= 1
    out.reverse()
    return out

def reference_distance(blocked, start, dest):
    q=deque([(start,0)]); seen={start}
    while q:
        p,n=q.popleft()
        if p==dest: return n
        for dx,dy in DIRS:
            np=(p[0]+dx,p[1]+dy)
            if 0<=np[0]<W and 0<=np[1]<H and np not in blocked and np not in seen:
                seen.add(np); q.append((np,n+1))
    return None

rng=random.Random(0x5A0B0A)
for _ in range(20000):
    blocked={(x,y) for y in range(H) for x in range(W) if rng.random()<0.28}
    start=(rng.randrange(W),rng.randrange(H)); dest=(rng.randrange(W),rng.randrange(H))
    blocked.discard(start); blocked.discard(dest)
    path=c_style_path(blocked,start,dest)
    dist=reference_distance(blocked,start,dest)
    assert (path is None) == (dist is None)
    if path is None: continue
    assert len(path)==dist
    # C stores the persistent route four 2-bit directions per byte.
    packed=bytearray((len(path)+3)//4)
    for i,d in enumerate(path):
        packed[i>>2] |= d << ((i&3)*2)
    decoded=[(packed[i>>2] >> ((i&3)*2)) & 3 for i in range(len(path))]
    assert decoded==path
    p=start
    for d in path:
        dx,dy=DIRS[d]; p=(p[0]+dx,p[1]+dy)
        assert p not in blocked
    assert p==dest

print('PASS Sokoban mouse verification')
print('  UzeVBP timing: latch 9x, per-clock 34x, inter-word 9x')
print('  buttons: LMB=0x0100, RMB=0x0200')
print('  P1/P2 joypads merge into one logical player and coexist with a mouse on either port')
print('  20,000 randomized BFS cases matched shortest-path reference')
print('  path destinations never traverse wall/crate cells')
