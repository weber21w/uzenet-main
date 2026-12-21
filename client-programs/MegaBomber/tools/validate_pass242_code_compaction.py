#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gamedefines.h').read_text(); b=(R/'bot.h').read_text(); l=(R/'logic.h').read_text()
u=(R/'uzenet.h').read_text(); i=(R/'input.h').read_text(); gui=(R/'gui.h').read_text()
assert 'static inline u8 MbU8Diff' in g
assert 'BotDiff(' not in b and 'MbU8Diff(' in b
# Explosion work must be one shared body, visited in the original U,D,L,R order.
e=l[l.index('void ExplodeBomb'):l.index('bool IsGhost')]
assert 'bool u,d,l,r' not in e
assert 'for(u8 dir=UP;dir<=RIGHT;dir<<=1)' in e
assert 'u8 active=(UP|DOWN|LEFT|RIGHT);' in e
assert e.count('IsSolidForFire(t)')==1
assert e.count('DestroyBlock(tx,ty)')==1
assert e.count('SetMapTile(tx,ty,(BLOCK_START+4)+(bframe<<2))')==1
assert 'Map14TryPushRock(tx,ty,dir)' in e
# Network seat expansion no longer uses four variable shifts/read-modify-writes.
assert 'UzeNetSlotsFromMask' in u
assert 'playerslots=UzeNetSlotsFromMask(uzenet_network_mask);' in u
assert 'playerslots=UzeNetSlotsFromMask(uzenet_network_mask);' in gui
assert 'u8 lm=uzenet_local_mask;' in u and 'if(lm&1U)' in u
assert 'u8 nm=uzenet_network_mask;' in i and 'if(nm&1U)' in i
print('PASS pass242: shared explosion ray body, 8-bit geometry differences, compact UzeNet seat masks')

# Exhaustive semantics of the two arithmetic compactions.
def d8(a,b): return a-b if a>b else b-a
for a in range(256):
    for bb in range(256):
        assert d8(a,bb)==abs(a-bb)
def slots_ref(m):
    v=0x55
    for n in range(4):
        if m&(1<<n): v &= ~(3<<(n*2))
    return v&0xff
def slots_new(m):
    m &= 0x0f
    m=(m|(m<<2))&0x33
    m=(m|(m<<1))&0x55
    return 0x55 & (~m&0xff)
for m in range(16): assert slots_new(m)==slots_ref(m)
# Reference ordering for explosion rays: at each radius U,D,L,R, with a ray
# disappearing only after its first solid cell.  The compact loop must preserve
# that sequence because DestroyBlock() advances the shared PRNG.
UP,DOWN,LEFT,RIGHT=1,2,4,8
def old_order(x,y,rng,solid):
    active={UP:1,DOWN:1,LEFT:1,RIGHT:1}; out=[]
    for dist in range(2,rng+1,2):
        if dist>y-2: active[UP]=0
        if y+dist>23: active[DOWN]=0
        if dist>x: active[LEFT]=0
        if x+dist>29: active[RIGHT]=0
        for d in (UP,DOWN,LEFT,RIGHT):
            if not active[d]: continue
            q=(x,y-dist) if d==UP else (x,y+dist) if d==DOWN else (x-dist,y) if d==LEFT else (x+dist,y)
            out.append((dist,d,q,dist==rng))
            if solid.get((d,dist),0): active[d]=0
    return out
def compact_order(x,y,rng,solid):
    active=UP|DOWN|LEFT|RIGHT; out=[]
    for dist in range(2,rng+1,2):
        d=UP
        while d<=RIGHT:
            if active&d:
                if d==UP:
                    if dist>y-2: active&=~d; d<<=1; continue
                    q=(x,y-dist)
                elif d==DOWN:
                    if y+dist>23: active&=~d; d<<=1; continue
                    q=(x,y+dist)
                elif d==LEFT:
                    if dist>x: active&=~d; d<<=1; continue
                    q=(x-dist,y)
                else:
                    if x+dist>29: active&=~d; d<<=1; continue
                    q=(x+dist,y)
                out.append((dist,d,q,dist==rng))
                if solid.get((d,dist),0): active&=~d
            d<<=1
        if not active: break
    return out
for x in range(0,30,2):
  for y in range(2,24,2):
    for rng in range(2,28,2):
      # deterministic representative stop distance for each ray, including no stop
      for salt in range(5):
        solid={}
        for n,d in enumerate((UP,DOWN,LEFT,RIGHT)):
          k=((x+y+rng+salt+n*3)//2)%(rng//2+1)
          if k: solid[(d,k*2)]=1
        assert compact_order(x,y,rng,solid)==old_order(x,y,rng,solid)
print('PASS pass242 semantic equivalence: u8 diff, seat expansion, and explosion ray order')
