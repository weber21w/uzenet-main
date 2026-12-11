#!/usr/bin/env python3
"""Generate SPI-RAM BSP-pruning data from a generated hybrid map header.

The visibility test connects rendered source and target subsector samples
through two-sided geometry while one-sided walls block proper crossings.
The generator converts each source leaf's visibility set into a 2-bit child-relevance
mask for every BSP node and appends those rows to the existing external-support
blob.  Runtime therefore loads one small row when the player changes subsector.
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


def orient(a, b, c):
    return (b[0]-a[0])*(c[1]-a[1]) - (b[1]-a[1])*(c[0]-a[0])


def proper_cross(a, b, c, d):
    o1, o2, o3, o4 = orient(a,b,c), orient(a,b,d), orient(c,d,a), orient(c,d,b)
    return (((o1>0 and o2<0) or (o2>0 and o1<0)) and
            ((o3>0 and o4<0) or (o4>0 and o3<0)))


def unpack_child10(v: int):
    return ('leaf', v & 0x1ff) if (v & 0x200) else ('node', v & 0x1ff)


def generate(text: str):
    if macro(text, 'DOOM_VERTEX_NIBBLE_PACKED') != 0 or macro(text, 'DOOM_SSECTOR_COUNT_PACKED') != 0:
        raise SystemExit('BSP PVS currently expects hybrid byte-aligned Jaguar headers')

    vr = numbers(body(text, 'doom_vertices'))
    if len(vr) % 3:
        raise SystemExit('bad doom_vertices initializer')
    verts=[]
    for i in range(0, len(vr), 3):
        p=vr[i] | (vr[i+1]<<8) | (vr[i+2]<<16)
        verts.append((sign10(p), sign10(p>>10)))

    states=tuples(text, 'doom_seg_states')
    segs=[]
    for row in tuples(text, 'doom_segs'):
        if len(row) != 4:
            raise SystemExit('expects 4-byte hybrid DoomSeg records')
        b0,b1,b2,sti=row
        p=b0 | (b1<<8) | (b2<<16)
        segs.append((p&0x3ff, (p>>10)&0x3ff, states[sti][1]))

    ssecs=[]
    for p in numbers(body(text, 'doom_ssectors')):
        ssecs.append((p&0x07ff, p>>11))
    nss=macro(text, 'DOOM_SSECTOR_COUNT')
    nnodes=macro(text, 'DOOM_NODE_COUNT')
    if len(ssecs) != nss:
        raise SystemExit('subsector table size mismatch')

    # First (compact/hybrid) doom_nodes initializer is the one compiled when

    node_rows=tuples(text, 'doom_nodes')
    if len(node_rows) != nnodes or any(len(r) != 5 for r in node_rows):
        raise SystemExit('expects 5-byte compact/hybrid DoomNode records')
    children=[]
    for rb0,rb1,rb2,rb3,_dir in node_rows:
        p=rb0 | (rb1<<8) | (rb2<<16) | (rb3<<24)
        children.append((unpack_child10((p>>10)&0x3ff), unpack_child10((p>>20)&0x3ff)))

    samples=[]
    for first,count in ssecs:
        pts=set(); ends=[]
        for si in range(first, first+count):
            v1,v2,_=segs[si]
            a,b=verts[v1],verts[v2]
            pts.add(a); pts.add(b)
            pts.add(((a[0]+b[0])/2.0, (a[1]+b[1])/2.0))
            ends.extend((a,b))
        if ends:
            pts.add((sum(x for x,y in ends)/len(ends), sum(y for x,y in ends)/len(ends)))
        samples.append(tuple(sorted(pts)))

    blockers={}
    for v1,v2,flags in segs:
        if flags & 0x08:  # DOOM_SEG_TWOSIDED
            continue
        a,b=verts[v1],verts[v2]
        key=tuple(sorted((a,b)))
        blockers[key]=(min(a[0],b[0]),max(a[0],b[0]),min(a[1],b[1]),max(a[1],b[1]),a,b)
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

    visibility=[]
    allset=set(range(nss))
    for src in range(nss):
        if not samples[src]:
            visible=set(allset)
        else:
            visible={src}
            for dst in range(nss):
                if dst==src:
                    continue
                if not samples[dst]:
                    visible.add(dst)
                    continue
                hit=False
                for a in samples[src]:
                    for b in samples[dst]:
                        aa,bb=(b,a) if b<a else (a,b)
                        if clear_cached(aa,bb):
                            hit=True
                            break
                    if hit:
                        break
                if hit:
                    visible.add(dst)
        visibility.append(visible)

    row_bytes=(nnodes+3)//4
    raw=bytearray()
    vis_counts=[]; node_counts=[]; side_counts=[]
    for visible in visibility:
        # Memoized subtree relevance lets each node encode whether child0,
        # child1, both, or neither can lead to a potentially visible leaf.
        memo={}
        def relevant(child):
            kind,idx=child
            if kind=='leaf':
                return idx in visible
            if idx in memo:
                return memo[idx]
            c0,c1=children[idx]
            v=relevant(c0) or relevant(c1)
            memo[idx]=v
            return v

        row=bytearray(row_bytes)
        relevant_nodes=0; side_nodes=0
        for ni,(c0,c1) in enumerate(children):
            mask=(1 if relevant(c0) else 0) | (2 if relevant(c1) else 0)
            if mask:
                relevant_nodes += 1
            if mask == 3:
                side_nodes += 1
            row[ni>>2] |= mask << ((ni&3)*2)
        raw += row
        vis_counts.append(len(visible)); node_counts.append(relevant_nodes); side_counts.append(side_nodes)

    stats={
        'row_bytes':row_bytes,
        'bytes':len(raw),
        'vis_min':min(vis_counts),'vis_avg':sum(vis_counts)/len(vis_counts),'vis_max':max(vis_counts),
        'node_min':min(node_counts),'node_avg':sum(node_counts)/len(node_counts),'node_max':max(node_counts),
        'side_min':min(side_counts),'side_avg':sum(side_counts)/len(side_counts),'side_max':max(side_counts),
        'rays':clear_cached.cache_info().currsize,
    }
    return bytes(raw),stats


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--input', required=True, type=Path)
    ap.add_argument('--support-input', required=True, type=Path)
    ap.add_argument('--output-header', required=True, type=Path)
    ap.add_argument('--output-support', required=True, type=Path)
    args=ap.parse_args()

    text=args.input.read_text()
    base=args.support_input.read_bytes()
    if len(base)<4 or base[:4] != b'DWS1':
        raise SystemExit(f'{args.support_input}: not a DWS1 support blob')
    raw,st=generate(text)
    ofs=len(base); total=ofs+len(raw)
    if total>0xffff:
        raise SystemExit(f'combined support blob exceeds one 64K SPI bank ({total})')

    args.output_support.parent.mkdir(parents=True,exist_ok=True)
    args.output_support.write_bytes(base+raw)
    args.output_header.parent.mkdir(parents=True,exist_ok=True)
    with args.output_header.open('w') as f:
        f.write('/* AUTO-GENERATED SPI-RAM BSP PVS accelerator. */\n')
        f.write('#ifndef DOOM_BSP_PVS_H\n#define DOOM_BSP_PVS_H\n')
        f.write('#define DOOM_BSP_PVS_AVAILABLE 1\n')
        f.write(f'#define DOOM_BSP_PVS_OFS {ofs}u\n')
        f.write(f'#define DOOM_BSP_PVS_ROW_BYTES {st["row_bytes"]}u\n')
        f.write(f'#define DOOM_BSP_PVS_BYTES {st["bytes"]}u\n')
        f.write(f'#define DOOM_BSP_PVS_MIN_VISIBLE {st["vis_min"]}u\n')
        f.write(f'#define DOOM_BSP_PVS_MAX_VISIBLE {st["vis_max"]}u\n')
        f.write(f'#define DOOM_BSP_PVS_MIN_NODES {st["node_min"]}u\n')
        f.write(f'#define DOOM_BSP_PVS_MAX_NODES {st["node_max"]}u\n')
        f.write(f'#define DOOM_BSP_PVS_MIN_SIDE_NODES {st["side_min"]}u\n')
        f.write(f'#define DOOM_BSP_PVS_MAX_SIDE_NODES {st["side_max"]}u\n')
        f.write(f'#define DOOM_BSP_PVS_SUPPORT_SIZE {total}u\n')
        f.write('#undef DOOM_SUPPORT_SIZE\n#define DOOM_SUPPORT_SIZE DOOM_BSP_PVS_SUPPORT_SIZE\n')
        f.write('#endif\n')

    print(f'{args.input.name}: BSP PVS row {st["row_bytes"]} bytes, matrix {st["bytes"]} bytes; '
          f'visible leaves min/avg/max {st["vis_min"]}/{st["vis_avg"]:.1f}/{st["vis_max"]}; '
          f'relevant nodes {st["node_min"]}/{st["node_avg"]:.1f}/{st["node_max"]}; '
          f'side nodes {st["side_min"]}/{st["side_avg"]:.1f}/{st["side_max"]}; '
          f'combined support {total} bytes')


if __name__=='__main__':
    main()
