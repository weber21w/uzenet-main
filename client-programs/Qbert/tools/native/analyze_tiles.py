#!/usr/bin/env python3
"""Count exact native tile working sets in the firmware-rendered reference."""
import argparse,collections,json,mmap
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
path=ROOT/'build/native-frames.bin'
parser=argparse.ArgumentParser();parser.add_argument('--normalize',action='store_true');parser.add_argument('--align-camera',action='store_true');args=parser.parse_args()
metadata=(ROOT/'build/native-meta.bin').read_bytes() if args.normalize or args.align_camera else b''
sets=[];counts=collections.Counter()
with path.open('rb') as source,mmap.mmap(source.fileno(),0,access=mmap.ACCESS_READ) as data:
    assert len(data)%8192==0
    for frame in range(len(data)//8192):
        base=frame*8192;tiles=[]
        pixels=data[base:base+8192];fx=fy=0
        if args.normalize:
            mapping={0:0,5:5,6:6,7:7}
            available=[c for c in range(16) if c not in mapping]
            for c in list(metadata[frame*5:frame*5+3])+list(range(16)):
                if c not in mapping:mapping[c]=available.pop(0)
            table=bytes((mapping[b>>4]<<4)|mapping[b&15] for b in range(256))
            pixels=pixels.translate(table)
        if args.align_camera:
            fx,fy=metadata[frame*5+3:frame*5+5]
        size=136 if args.align_camera else 128;stride=size//2
        if fx or fy:
            expanded=bytearray(size*stride)
            for y in range(128):
                for x in range(128):
                    c=(pixels[y*64+x//2]>>(0 if x&1 else 4))&15
                    at=(y+fy)*stride+(x+fx)//2
                    expanded[at]|=c<<(0 if (x+fx)&1 else 4)
            pixels=expanded
        elif size==136:
            pixels=b''.join(pixels[y*64:y*64+64]+b'\0'*4 for y in range(128))+bytes(8*68)
        for y in range(0,size,8):
            for x in range(0,stride,4):
                tile=b''.join(pixels[(y+r)*stride+x:(y+r)*stride+x+4] for r in range(8))
                tiles.append(tile)
        counts.update(tiles);sets.append(set(tiles))
solids=[bytes([c*17])*32 for c in range(16)]
ordered=solids+[tile for tile,n in counts.most_common() if tile not in solids]
def percentile(v,p):return sorted(v)[min(len(v)-1,int(len(v)*p))]
report=dict(frames=len(sets),unique_tile_patterns=len(counts),normalized_palette=args.normalize,camera_alignment=args.align_camera,configurations=[])
for pool in [24,32,40,48,64]:
    rom=ordered[:256-pool];known=set(rom)
    live=[s-known for s in sets]
    one=[len(s) for s in live]
    two=[len(live[i]|live[max(0,i-1)]) for i in range(len(live))]
    record=dict(ram_tiles=pool,rom_tiles=len(rom),ram_pixel_bytes=pool*32,
        maximum_single_frame=max(one),median_single_frame=percentile(one,.5),p95_single_frame=percentile(one,.95),
        maximum_two_frame_union=max(two),p95_two_frame_union=percentile(two,.95),
        frames_fitting_single_pool_percent=100*sum(n<=pool for n in one)/len(one),
        frames_fitting_double_buffer_percent=100*sum(n<=pool for n in two)/len(two))
    report['configurations'].append(record)
tag=('-palette' if args.normalize else '')+('-aligned' if args.align_camera else '')
(ROOT/f'verification/native-tile-working-set{tag}.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
