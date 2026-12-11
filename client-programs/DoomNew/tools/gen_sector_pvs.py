#!/usr/bin/env python3
"""Generate a conservative sector-keyed PVS from a bundled compact map header.

deliberately treats every two-sided render seg as transparent while
one-sided walls block 2-D sight lines.  This keeps dynamic doors/lifts safe: a
portal that may open can never be baked out of the PVS.  Each Doom sector is
sampled at the centers and boundary vertices of all of its rendered
subsectors.  Rays touching wall endpoints are considered clear, intentionally
biasing toward over-inclusion rather than missing geometry.
"""
from __future__ import annotations
import argparse, re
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

    def macro(name):
        m=re.search(rf"^#define\s+{re.escape(name)}\s+(\d+)u?\s*$",text,re.M)
        if not m: raise SystemExit(f"missing {name}")
        return int(m.group(1))

    if macro('DOOM_VERTEX_NIBBLE_PACKED') != 0 or macro('DOOM_SSECTOR_COUNT_PACKED') != 0:
        raise SystemExit('PVS generator currently expects hybrid byte-aligned Jaguar headers')

    vr= numbers(body(text,'doom_vertices'))
    if len(vr)%3: raise SystemExit('bad doom_vertices initializer')
    verts=[]
    for i in range(0,len(vr),3):
        p=vr[i] | (vr[i+1]<<8) | (vr[i+2]<<16)
        verts.append((sign10(p),sign10(p>>10)))

    states=tuples(text,'doom_seg_states')
    segs=[]
    for row in tuples(text,'doom_segs'):
        if len(row)!=4: raise SystemExit('expects 4-byte hybrid DoomSeg records')
        b0,b1,b2,sti=row
        p=b0 | (b1<<8) | (b2<<16)
        flags=states[sti][1]
        segs.append((p&0x3ff,(p>>10)&0x3ff,flags))

    ssecs=[]
    for p in numbers(body(text,'doom_ssectors')):
        ssecs.append((p&0x07ff,p>>11))
    ss_sector=numbers(body(text,'doom_ss_sector'))
    nsec=macro('DOOM_SECTOR_COUNT')
    if len(ssecs)!=macro('DOOM_SSECTOR_COUNT') or len(ss_sector)!=len(ssecs):
        raise SystemExit('subsector table size mismatch')

    # Sector samples: every rendered subsector center plus every boundary
    # vertex.  Empty rendered leaves inherit no extra sample, but their Doom
    # sector normally has samples from sibling leaves.
    sec_samples=[set() for _ in range(nsec)]
    for ss,(first,count) in enumerate(ssecs):
        pts=[]
        for si in range(first,first+count):
            v1,v2,_=segs[si]
            a,b=verts[v1],verts[v2]
            pts.extend((a,b)); sec_samples[ss_sector[ss]].add(a); sec_samples[ss_sector[ss]].add(b)
        if pts:
            cx=sum(x for x,y in pts)/len(pts); cy=sum(y for x,y in pts)/len(pts)
            sec_samples[ss_sector[ss]].add((cx,cy))

    # Only one-sided geometry blocks the offline PVS.  Two-sided segs are
    # transparent even if initially closed, so opening a door/lift cannot make
    # previously culled geometry visible.
    blockers=[]
    for v1,v2,flags in segs:
        if flags & 0x08: # DOOM_SEG_TWOSIDED
            continue
        a,b=verts[v1],verts[v2]
        blockers.append((min(a[0],b[0]),max(a[0],b[0]),min(a[1],b[1]),max(a[1],b[1]),a,b))

    def clear(a,b):
        minx,maxx=sorted((a[0],b[0])); miny,maxy=sorted((a[1],b[1]))
        for x0,x1,y0,y1,c,d in blockers:
            if x1<minx or x0>maxx or y1<miny or y0>maxy:
                continue
            if proper_cross(a,b,c,d):
                return False
        return True

    samples=[list(s) for s in sec_samples]
    # A missing sample must never cause a false cull.  Make such sectors see
    # everything; this should be rare and is intentionally conservative.
    rows=[]
    for src in range(nsec):
        visible=set(range(nsec)) if not samples[src] else {src}
        if samples[src]:
            for dst in range(nsec):
                if dst==src: continue
                if not samples[dst]:
                    visible.add(dst); continue
                hit=False
                for a in samples[src]:
                    for b in samples[dst]:
                        if clear(a,b):
                            hit=True; break
                    if hit: break
                if hit: visible.add(dst)
        rows.append(visible)

    row_bytes=(nsec+7)//8
    raw=[]
    counts=[]
    for vis in rows:
        counts.append(len(vis))
        r=[0]*row_bytes
        for sec in vis: r[sec>>3] |= 1<<(sec&7)
        raw.extend(r)

    args.output.parent.mkdir(parents=True,exist_ok=True)
    with args.output.open('w') as f:
        f.write('/* AUTO-GENERATED conservative sector PVS. */\n')
        f.write('#ifndef DOOM_SECTOR_PVS_H\n#define DOOM_SECTOR_PVS_H\n')
        f.write('#include <avr/pgmspace.h>\n#include <stdint.h>\n')
        f.write('#define DOOM_SECTOR_PVS_AVAILABLE 1\n')
        f.write(f'#define DOOM_SECTOR_PVS_ROW_BYTES {row_bytes}u\n')
        f.write(f'#define DOOM_SECTOR_PVS_BYTES {len(raw)}u\n')
        f.write(f'#define DOOM_SECTOR_PVS_MIN_VISIBLE {min(counts)}u\n')
        f.write(f'#define DOOM_SECTOR_PVS_MAX_VISIBLE {max(counts)}u\n')
        f.write(f'#define DOOM_SECTOR_PVS_TOTAL_VISIBLE {sum(counts)}u\n')
        f.write('static const uint8_t doom_sector_pvs[DOOM_SECTOR_PVS_BYTES] PROGMEM = {\n')
        for i in range(0,len(raw),16):
            f.write('    '+', '.join(f'0x{x:02x}u' for x in raw[i:i+16])+',\n')
        f.write('};\n#endif\n')
    avg=sum(counts)/len(counts)
    print(f'{args.input.name}: PVS {len(raw)} bytes, visible sectors min={min(counts)} avg={avg:.1f} max={max(counts)} / {nsec}')

if __name__=='__main__': main()
