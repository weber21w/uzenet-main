#!/usr/bin/env python3
"""Build a compact MAP0-only shared sprite/frame variant.

MAP0 has no stage mechanic that puts players through an airborne jump arc.
The authored THROW poses are also used for ordinary glove throws, so MAP0
aliases those four logical frames to the corresponding PICKUP poses.  This
allows the eight packed 4bpp player tiles used only by THROW/JUMP to be
omitted from the base ROM while keeping glove throwing functional.

Run immediately after rebuild_sprites.py.  It wraps bomber.inc, frames.inc and
spriteoffsets.inc in MAP==0 conditionals; non-base maps remain byte-identical
to rebuild_sprites.py output.
"""
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
G=ROOT/'data'/'graphics'

# Full-bank tile indices referenced only by authored THROW/JUMP poses.
# 0,30,75 and 134 are shared with other poses.
DROP={132,133,135,136,137,138,139,140}
DROP_SORT=sorted(DROP)
FULL_PLAYER_TILES=164


def remap_tile(t):
    if t==255:
        return 255
    if t in DROP:
        raise SystemExit(f'MAP0 reachable frame still references dropped player tile {t}')
    return t-sum(1 for d in DROP_SORT if d<t)


def parse_bomber(text):
    blocks=[]
    pat=re.compile(r'/\* tile (\d+) \*/\n((?:\s+0x[0-9A-Fa-f]{2}(?:,0x[0-9A-Fa-f]{2}){3},\n){8})')
    for m in pat.finditer(text):
        blocks.append((int(m.group(1)),m.group(2)))
    if len(blocks)!=FULL_PLAYER_TILES or [i for i,_ in blocks]!=list(range(FULL_PLAYER_TILES)):
        raise SystemExit(f'expected {FULL_PLAYER_TILES} sequential player tiles, found {len(blocks)}')
    return blocks


def make_map0_bomber(full):
    blocks=parse_bomber(full)
    out=['/* MAP0 compact player bank: authored THROW/JUMP-only tiles omitted. */','']
    ni=0
    for oi,body in blocks:
        if oi in DROP:
            continue
        out += [f'/* tile {ni} (full {oi}) */',body.rstrip(),'']
        ni+=1
    if ni != FULL_PLAYER_TILES-len(DROP):
        raise SystemExit('bad MAP0 player tile count')
    return '\n'.join(out)


def parse_frames(full):
    mm=re.search(r'const unsigned char FrameMap\[\] PROGMEM = \{(.*?)\n#if MAP == 4 \|\| \(MAP == 20 && MYSTERY_CART_GIMMICK\)',full,re.S)
    if not mm: raise SystemExit('FrameMap block not found')
    fmap=[int(x) for x in re.findall(r'\b\d+\b',mm.group(1))]
    if len(fmap)!=98: raise SystemExit(f'expected 98 shared logical frames, found {len(fmap)}')

    table_start=full.index('const unsigned char FrameTable[] PROGMEM = {')
    table_body_start=table_start+len('const unsigned char FrameTable[] PROGMEM = {')
    special=full.index('\n#if MAP == 4\n#include "map4/specialframes.inc"',table_body_start)
    table_text=full[table_body_start:special]
    frames=[]
    pat=re.compile(r'/\* frame (\d+): ([^*]+) \*/\s*([^/]+?)(?=/\* frame|\Z)',re.S)
    for m in pat.finditer(table_text):
        vals=[int(x,0) for x in re.findall(r'0x[0-9A-Fa-f]+|\b\d+\b',m.group(3))]
        if len(vals)!=7: raise SystemExit(f'physical frame {m.group(1)} has {len(vals)} values')
        frames.append((int(m.group(1)),m.group(2).strip(),vals))
    if len(frames)!=45 or [i for i,_,_ in frames]!=list(range(45)):
        raise SystemExit(f'expected 45 physical shared frames, found {len(frames)}')
    return fmap,frames,table_start


def make_map0_frame_block(fmap,frames):
    # THROW logical slots remain 76..79 but reuse PICKUP logical slots 72..75.
    # The shared table now folds whole-frame X mirrors through FrameMap bit 7,
    # so the four logical THROW poses occupy only three physical records.
    throw_phys={fmap[76+i]&0x7f for i in range(4)}
    for i in range(4):
        fmap[76+i]=fmap[72+i]

    users={p:[] for p in throw_phys}
    for li,code in enumerate(fmap):
        p=code&0x7f
        if p in users: users[p].append(li)
    if any(users[p] for p in users):
        raise SystemExit(f'throw physical frames still reachable: {users}')

    def rphys(p):
        return p-sum(1 for d in throw_phys if d<p)
    fmap=[(code&0x80)|rphys(code&0x7f) for code in fmap]

    kept=[]
    for oi,name,vals in frames:
        if oi in throw_phys:
            continue
        vals=vals[:]
        vals[:6]=[remap_tile(v) for v in vals[:6]]
        kept.append((rphys(oi),name,vals))
    if len(kept)!=42 or [i for i,_,_ in kept]!=list(range(42)):
        raise SystemExit('bad compact physical frame table')

    out=['/* MAP0 compact frame tables: THROW logical frames alias PICKUP. */',
         'const unsigned char FrameMap[] PROGMEM = {']
    for i in range(0,len(fmap),20):
        out.append('  '+','.join(str(v) for v in fmap[i:i+20])+',')
    out += ['};','const unsigned char FrameTable[] PROGMEM = {']
    for fi,name,vals in kept:
        out += [f'  /* frame {fi}: {name} */',
                f'  {vals[0] if vals[0]!=255 else "0xFF"},{vals[1] if vals[1]!=255 else "0xFF"},',
                f'  {vals[2] if vals[2]!=255 else "0xFF"},{vals[3] if vals[3]!=255 else "0xFF"},',
                f'  {vals[4] if vals[4]!=255 else "0xFF"},{vals[5] if vals[5]!=255 else "0xFF"},',
                f'  {vals[6]},','']
    out += ['};']
    return '\n'.join(out)


def wrap_frames(full):
    fmap,frames,table_start=parse_frames(full)
    tail=full.index('const char FireSequence[] PROGMEM = {',table_start)
    # Keep generated macro definitions before FrameMap. Replace only the two
    # data arrays; preserve the non-MAP0 full block byte-for-byte.
    fmap_start=full.index('const unsigned char FrameMap[] PROGMEM = {')
    full_arrays=full[fmap_start:tail].rstrip()
    compact=make_map0_frame_block(fmap,frames)
    return full[:fmap_start]+'#if MAP == 0\n'+compact+'\n#else\n'+full_arrays+'\n#endif\n'+full[tail:]


def wrap_offsets(full):
    vals={k:int(v) for k,v in re.findall(r'#define (FIRSTDEATHSPRITE|FIRSTBOMBSPRITE|SHADOW_SPRITE|BLOCK_SPRITE|FIRSTSPECIALSPRITE) (\d+)',full)}
    expect={'FIRSTDEATHSPRITE':164,'FIRSTBOMBSPRITE':176,'SHADOW_SPRITE':163,'BLOCK_SPRITE':188,'FIRSTSPECIALSPRITE':191}
    if vals!=expect: raise SystemExit(f'unexpected full sprite offsets: {vals}')
    compact={k:remap_tile(v) for k,v in vals.items()}
    lines=['/* Generated from sprites.png by tools/rebuild_sprites.py; MAP0 compact overlay. */','#if MAP == 0']
    for k in ('FIRSTDEATHSPRITE','FIRSTBOMBSPRITE','SHADOW_SPRITE','BLOCK_SPRITE','FIRSTSPECIALSPRITE'):
        lines.append(f'#define {k} {compact[k]}')
    lines += ['#else']
    for k in ('FIRSTDEATHSPRITE','FIRSTBOMBSPRITE','SHADOW_SPRITE','BLOCK_SPRITE','FIRSTSPECIALSPRITE'):
        lines.append(f'#define {k} {vals[k]}')
    lines += ['#endif','']
    return '\n'.join(lines)

bomber=G/'bomber.inc'; frames=G/'frames.inc'; offsets=G/'spriteoffsets.inc'
full_bomber=bomber.read_text(); full_frames=frames.read_text(); full_offsets=offsets.read_text()
# Refuse to postprocess twice; this catches generation-order bugs.
if '#if MAP == 0' in full_bomber or '#if MAP == 0' in full_frames:
    raise SystemExit('optimize_map0_sprites.py must run immediately after rebuild_sprites.py')
map0_bomber=make_map0_bomber(full_bomber)
bomber.write_text('#if MAP == 0\n'+map0_bomber+'\n#else\n'+full_bomber.rstrip()+'\n#endif\n')
frames.write_text(wrap_frames(full_frames))
offsets.write_text(wrap_offsets(full_offsets))
print('MAP0 sprite compaction: 8 packed tiles (256 bytes) + 3 physical frame records (21 bytes) removed; THROW aliases PICKUP')
