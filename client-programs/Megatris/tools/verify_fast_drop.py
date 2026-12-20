#!/usr/bin/env python3
"""Cross-check contour gravity against brute collision on random boards."""
import random
from pathlib import Path

W,H=10,22
pieces=[
 [[[0,1,1],[1,1,0],[0,0,0]],[[0,1,0],[0,1,1],[0,0,1]],[[0,0,0],[0,1,1],[1,1,0]],[[1,0,0],[1,1,0],[0,1,0]]],
 [[[1,0,0],[1,1,1],[0,0,0]],[[0,1,1],[0,1,0],[0,1,0]],[[0,0,0],[1,1,1],[0,0,1]],[[0,1,0],[0,1,0],[1,1,0]]],
 [[[0,0,1],[1,1,1],[0,0,0]],[[0,1,0],[0,1,0],[0,1,1]],[[0,0,0],[1,1,1],[1,0,0]],[[1,1,0],[0,1,0],[0,1,0]]],
 [[[1,1],[1,1]]]*4,
 [[[0,1,0],[1,1,1],[0,0,0]],[[0,1,0],[0,1,1],[0,1,0]],[[0,0,0],[1,1,1],[0,1,0]],[[0,1,0],[1,1,0],[0,1,0]]],
 [[[0,0,0,0],[1,1,1,1],[0,0,0,0],[0,0,0,0]],[[0,0,1,0],[0,0,1,0],[0,0,1,0],[0,0,1,0]],[[0,0,0,0],[0,0,0,0],[1,1,1,1],[0,0,0,0]],[[0,1,0,0],[0,1,0,0],[0,1,0,0],[0,1,0,0]]],
 [[[1,1,0],[0,1,1],[0,0,0]],[[0,0,1],[0,1,1],[0,1,0]],[[0,0,0],[1,1,0],[0,1,1]],[[0,1,0],[1,1,0],[1,0,0]]],
]

# Validate the C collision-profile table itself against the authoritative matrices.
import re
source=(Path(__file__).resolve().parents[1]/"Megatris.c").read_text()
entries=[tuple(int(v) for v in m) for m in re.findall(
    r"CPU_SHAPE\(([-0-9]+),([-0-9]+),([-0-9]+),([-0-9]+),\s*"
    r"([-0-9]+),([-0-9]+),([-0-9]+),([-0-9]+),\s*([-0-9]+),([-0-9]+)\)", source)]
if len(entries)!=28:
    raise SystemExit(f"expected 28 C CPU_SHAPE entries, found {len(entries)}")
expected=[]
for block in pieces:
    for shape in block:
        rows=[]; bottoms=[-1]*4; xs=[]
        for y,row in enumerate(shape):
            mask=0
            for x,v in enumerate(row):
                if v:
                    mask|=1<<x; bottoms[x]=y; xs.append(x)
            rows.append(mask)
        rows += [0]*(4-len(rows))
        expected.append(tuple(rows+bottoms+[min(xs),max(xs)]))
if entries!=expected:
    for i,(a,b) in enumerate(zip(entries,expected)):
        if a!=b: raise SystemExit(f"CPU_SHAPE table mismatch at entry {i}: C={a} expected={b}")


def cells(shape):
    return [(x,y) for y,row in enumerate(shape) for x,v in enumerate(row) if v]

def brute(board, shape, px):
    cs=cells(shape)
    if any(px+x<0 or px+x>=W for x,y in cs): return None
    def fit(py):
        for x,y in cs:
            yy=py+y
            if yy>=H: return False
            if yy>=0 and board[yy][px+x]: return False
        return True
    if not fit(0): return None
    y=0
    while fit(y+1): y+=1
    return y

def fast(board, shape, px):
    cs=cells(shape)
    if any(px+x<0 or px+x>=W for x,y in cs): return None
    tops=[]
    for x in range(W):
        t=H
        for y in range(H):
            if board[y][x]: t=y; break
        tops.append(t)
    bottom={}
    for x,y in cs: bottom[x]=max(bottom.get(x,-1),y)
    y=min(tops[px+x]-b-1 for x,b in bottom.items())
    return y if y>=0 else None

def brute_fit(board,shape,px,py):
    for x,y in cells(shape):
        xx=px+x; yy=py+y
        if xx<0 or xx>=W or yy>=H: return False
        if yy>=0 and board[yy][xx]: return False
    return True

def mask_fit(board,shape,px,py):
    cs=cells(shape)
    if any(px+x<0 or px+x>=W for x,y in cs): return False
    rowbits=[]
    for row in board:
        m=0
        for x,v in enumerate(row):
            if v: m|=1<<x
        rowbits.append(m)
    for ly,row in enumerate(shape):
        m=sum((1<<x) for x,v in enumerate(row) if v)
        if not m: continue
        yy=py+ly
        if yy>=H: return False
        if yy>=0:
            fm=(m<<px) if px>=0 else (m>>(-px))
            if rowbits[yy]&fm: return False
    return True

rng=random.Random(0x4d454741)
for n in range(12000):
    # Boards may contain holes; contour gravity must still agree because a falling
    # piece can never pass the first occupied cell in a column.
    board=[[False]*W for _ in range(H)]
    for x in range(W):
        top=rng.randrange(4,H+1)
        for y in range(top,H):
            board[y][x]=(rng.random()>0.17)
    b=rng.randrange(7); r=rng.randrange(4); x=rng.randrange(-2,10)
    a=brute(board,pieces[b][r],x)
    q=fast(board,pieces[b][r],x)
    if a!=q:
        raise SystemExit(f"fast-drop mismatch case {n}: piece={b} rot={r} x={x} brute={a} fast={q}")
    py=rng.randrange(-2,H+1)
    if brute_fit(board,pieces[b][r],x,py)!=mask_fit(board,pieces[b][r],x,py):
        raise SystemExit(f"row-mask fit mismatch case {n}: piece={b} rot={r} x={x} y={py}")
print("Fast gravity/collision verification: PASS (12000 random placements)")
