#!/usr/bin/env python3
"""Generate an subsector-keyed conservative 2-D PVS.

moves the expensive visibility decision offline.  For each rendered BSP
leaf, sample all wall endpoints, wall midpoints, and the leaf's rendered-edge
centroid.  A target leaf is retained when any source/target sample pair has an
unobstructed 2-D segment with respect to one-sided walls.  Every two-sided line
is transparent so doors/lifts that may open are never baked shut.

This is intentionally a speed-first diagnostic.  The runtime still uses the
Doom BSP for exact front-to-back draw order; the PVS only decides whether a
leaf's entities/segs need to be projected at all.
"""
from __future__ import annotations
import argparse, functools, re
from pathlib import Path

NUM_RE = re.compile(r"0x[0-9A-Fa-f]+|\d+")

def body(text: str, name: str) -> str:
    m = re.search(rf"\b{re.escape(name)}\b[^=]*=\s*\{{(.*?)\}};", text, re.S)
    if not m:
        raise SystemExit(f"could not find initializer for {name}")
    return m.group(1)

def numbers(src: str):
    return [int(x, 0) for x in NUM_RE.findall(src)]

def tuples(text: str, name: str):
    return [tuple(numbers(x)) for x in re.findall(r"\{([^{}]*)\}", body(text, name))]

def macro(text: str, name: str) -> int:
    m = re.search(rf"^#define\s+{re.escape(name)}\s+(\d+)u?\s*$", text, re.M)
    if not m:
        raise SystemExit(f"missing {name}")
    return int(m.group(1))

def sign10(v: int) -> int:
    v &= 0x3ff
    return v - 0x400 if v & 0x200 else v

def orient(a,b,c):
    return (b[0]-a[0])*(c[1]-a[1]) - (b[1]-a[1])*(c[0]-a[0])

def proper_cross(a,b,c,d):
    o1,o2,o3,o4 = orient(a,b,c),orient(a,b,d),orient(c,d,a),orient(c,d,b)
    return (((o1>0 and o2<0) or (o2>0 and o1<0)) and
            ((o3>0 and o4<0) or (o4>0 and o3<0)))

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--input', required=True, type=Path)
    ap.add_argument('--output', required=True, type=Path)
    args=ap.parse_args()
    text=args.input.read_text()

    if macro(text,'DOOM_VERTEX_NIBBLE_PACKED') != 0 or macro(text,'DOOM_SSECTOR_COUNT_PACKED') != 0:
        raise SystemExit('subsector PVS currently expects hybrid byte-aligned Jaguar headers')

    vr=numbers(body(text,'doom_vertices'))
    if len(vr)%3:
        raise SystemExit('bad doom_vertices initializer')
    verts=[]
    for i in range(0,len(vr),3):
        p=vr[i] | (vr[i+1]<<8) | (vr[i+2]<<16)
        verts.append((sign10(p),sign10(p>>10)))

    states=tuples(text,'doom_seg_states')
    segs=[]
    for row in tuples(text,'doom_segs'):
        if len(row)!=4:
            raise SystemExit('expects 4-byte hybrid DoomSeg records')
        b0,b1,b2,sti=row
        p=b0 | (b1<<8) | (b2<<16)
        segs.append((p&0x3ff,(p>>10)&0x3ff,states[sti][1]))

    ssecs=[]
    for p in numbers(body(text,'doom_ssectors')):
        ssecs.append((p&0x07ff,p>>11))
    nss=macro(text,'DOOM_SSECTOR_COUNT')
    if len(ssecs)!=nss:
        raise SystemExit('subsector table size mismatch')

    # Each leaf receives wall endpoints, wall midpoints and a rendered-edge
    # centroid.  Endpoint/midpoint samples bias toward retaining narrow views.
    samples=[]
    for first,count in ssecs:
        pts=set(); ends=[]
        for si in range(first,first+count):
            v1,v2,_=segs[si]
            a,b=verts[v1],verts[v2]
            pts.add(a); pts.add(b)
            pts.add(((a[0]+b[0])/2.0,(a[1]+b[1])/2.0))
            ends.extend((a,b))
        if ends:
            pts.add((sum(x for x,y in ends)/len(ends),sum(y for x,y in ends)/len(ends)))
        samples.append(tuple(sorted(pts)))

    # Deduplicate one-sided blockers.  Touching endpoints do not block a ray;
    # only proper crossings cull, making the table intentionally permissive.
    blockers={}
    for v1,v2,flags in segs:
        if flags & 0x08: # DOOM_SEG_TWOSIDED
            continue
        a,b=verts[v1],verts[v2]
        key=tuple(sorted((a,b)))
        blockers[key]=(min(a[0],b[0]),max(a[0],b[0]),
                       min(a[1],b[1]),max(a[1],b[1]),a,b)
    blockers=tuple(blockers.values())

    @functools.lru_cache(maxsize=None)
    def clear_cached(a,b):
        minx,maxx=sorted((a[0],b[0])); miny,maxy=sorted((a[1],b[1]))
        for x0,x1,y0,y1,c,d in blockers:
            if x1<minx or x0>maxx or y1<miny or y0>maxy:
                continue
            if proper_cross(a,b,c,d):
                return False
        return True

    rows=[]; counts=[]
    allset=set(range(nss))
    for src in range(nss):
        # A leaf with no rendered boundary cannot be characterized from this
        # compact header.  Keep everything rather than risk a false cull.
        if not samples[src]:
            visible=set(allset)
        else:
            visible={src}
            for dst in range(nss):
                if dst==src:
                    continue
                if not samples[dst]:
                    visible.add(dst); continue
                hit=False
                for a in samples[src]:
                    for b in samples[dst]:
                        # Canonicalize point order to maximize cache reuse.
                        if b<a: aa,bb=b,a
                        else: aa,bb=a,b
                        if clear_cached(aa,bb):
                            hit=True; break
                    if hit: break
                if hit:
                    visible.add(dst)
        rows.append(visible); counts.append(len(visible))

    row_bytes=(nss+7)//8
    raw=[]
    for vis in rows:
        r=[0]*row_bytes
        for ss in vis:
            r[ss>>3] |= 1<<(ss&7)
        raw.extend(r)

    args.output.parent.mkdir(parents=True,exist_ok=True)
    with args.output.open('w') as f:
        f.write('/* AUTO-GENERATED subsector PVS. */\n')
        f.write('#ifndef DOOM_SUBSECTOR_PVS_H\n#define DOOM_SUBSECTOR_PVS_H\n')
        f.write('#include <avr/pgmspace.h>\n#include <stdint.h>\n')
        f.write('#define DOOM_SUBSECTOR_PVS_AVAILABLE 1\n')
        f.write(f'#define DOOM_SUBSECTOR_PVS_ROW_BYTES {row_bytes}u\n')
        f.write(f'#define DOOM_SUBSECTOR_PVS_BYTES {len(raw)}u\n')
        f.write(f'#define DOOM_SUBSECTOR_PVS_MIN_VISIBLE {min(counts)}u\n')
        f.write(f'#define DOOM_SUBSECTOR_PVS_MAX_VISIBLE {max(counts)}u\n')
        f.write('static const uint8_t doom_subsector_pvs[DOOM_SUBSECTOR_PVS_BYTES] PROGMEM = {\n')
        for i in range(0,len(raw),20):
            f.write('    '+', '.join(f'0x{x:02x}u' for x in raw[i:i+20])+',\n')
        f.write('};\n#endif\n')
    print(f'{args.input.name}: subsector PVS {len(raw)} bytes; visible leaves min/avg/max '
          f'{min(counts)}/{sum(counts)/len(counts):.1f}/{max(counts)} of {nss}; '
          f'{clear_cached.cache_info().currsize} unique rays tested')

if __name__=='__main__':
    main()
