#!/usr/bin/env python3
"""Regression check for pass252 frame-metadata X-mirror compaction."""
from pathlib import Path
import hashlib
import re

R=Path(__file__).resolve().parents[1]
FR=R/'data/graphics/frames.inc'
RM=R/'rendermisc.h'
EXPECTED_SHARED_HASH='fc9e7498252f27ed8ad4514b77891646e26c589c785d8d60e232c9c1c370a768'
EXPECTED_CART_HASH='1587d40e911449cc2245c2ebbd05630d74d57a5b92d878237b5a0f38576a1ce0'


def nums(s):
    s=re.sub(r'/\*.*?\*/','',s,flags=re.S)
    s=re.sub(r'//.*','',s)
    return [int(x,0) for x in re.findall(r'0x[0-9A-Fa-f]+|\b\d+\b',s)]


def expand(fmap,frames,n):
    out=[]
    for li in range(n):
        code=fmap[li]
        xm=(code>>7)&1
        fi=code&0x7f
        assert fi<len(frames), (li,code,len(frames))
        rec=frames[fi]
        mask=rec[6]
        if xm:
            mask=((mask&0x15)<<1)|((mask&0x2a)>>1)
            mask^=0x3f
        out.append(tuple((rec[slot^xm],(mask>>slot)&1) for slot in range(6)))
    return out


def sem_hash(frames):
    b=bytearray()
    for fr in frames:
        for tile,mir in fr:
            b.extend((tile,mir))
    return hashlib.sha256(b).hexdigest()


def parse_full_shared(text):
    # optimize_map0_sprites.py may have wrapped the generated full arrays.
    full=text.split('\n#else\n',1)[1] if '#if MAP == 0' in text else text
    m=re.search(r'const unsigned char FrameMap\[\] PROGMEM = \{(.*?)\n#if MAP == 4 \|\| MAP == 20',full,re.S)
    assert m
    fmap=nums(m.group(1))
    assert len(fmap)==98, len(fmap)
    t0=full.index('const unsigned char FrameTable[] PROGMEM = {')
    t0=full.index('{',t0)+1
    t1=full.index('\n#if MAP == 4\n#include "map4/specialframes.inc"',t0)
    body=full[t0:t1]
    records=[]
    for m in re.finditer(r'/\* frame (\d+):.*?\*/\s*(.*?)(?=/\* frame|\Z)',body,re.S):
        v=nums(m.group(2))
        assert len(v)==7, (m.group(1),v)
        records.append(v)
    assert len(records)==45, len(records)
    return fmap,records


def parse_special(path):
    text=path.read_text()
    text=re.sub(r'//.*','',text)
    vals=[]
    for tok in text.split(','):
        tok=tok.strip()
        if not tok:
            continue
        m=re.fullmatch(r'FIRSTSPECIALSPRITE\+(\d+)',tok)
        vals.append(int(m.group(1)) if m else int(tok,0))
    assert len(vals)==21, (path,len(vals))
    return [vals[i:i+7] for i in range(0,21,7)]


text=FR.read_text()
rm=RM.read_text()
assert '#define SHARED_UNIQUE_FRAMES 45' in text
assert 'FrameMap bit 7 horizontally mirrors a physical frame' in text
assert 'MirrorTable' not in text
assert 'u8 xmirror=(u8)(f>>7);' in rm
assert 'mirrors=pgm_read_byte(&FrameTable[fo+6]);' in rm
assert 'to^xmirror' in rm

fmap,records=parse_full_shared(text)
assert any(v&0x80 for v in fmap)
shared=expand(fmap,records,98)
assert sem_hash(shared)==EXPECTED_SHARED_HASH

# The right cart is a logical X-mirror of the left record, so only 3 physical
# records are present but all four pass251 orientations remain byte-semantic.
for mp in (4,20):
    sp=parse_special(R/f'data/graphics/map{mp}/specialframes.inc')
    assert sp[0][6]==0x2a and sp[1][6]==0x2a and sp[2][6]==0x20
    sfmap=[0,1,2,0x80|2]
    cart=expand(sfmap,sp,4)
    assert sem_hash(cart)==EXPECTED_CART_HASH

# When the MAP0 postprocessor has run, its prior throw-frame compaction must
# still layer cleanly on top of pass252.  The source archive can also contain
# the normal pre-postprocess generated form; Makefile runs the postprocessor.
if '#if MAP == 0' in text:
    map0=text.split('#if MAP == 0',1)[1].split('\n#else\n',1)[0]
    assert len(re.findall(r'/\* frame \d+:',map0))==42
else:
    opt=(R/'tools/optimize_map0_sprites.py').read_text()
    assert 'expected 45 physical shared frames' in opt and 'len(kept)!=42' in opt
print('PASS: pass252 preserves all shared/cart frame semantics with 45 shared + 3 cart physical records and no MirrorTable')
