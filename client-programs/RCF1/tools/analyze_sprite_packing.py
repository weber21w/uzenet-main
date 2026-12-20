"""Evaluate compensated 8x8 source-piece packing without changing the ROM.

Search every legal integer translation of each piece, keeping all its opaque
pixels inside its source tile. One fixed solution per source frame minimizes
the sum of destination-cell counts over the 64 fine-scroll phases. Validate
pixel identity, transparent overlap, flips and cell sharing independently.
"""
from pathlib import Path
from collections import Counter
from itertools import product
import argparse,csv,hashlib,json,re,time

ROOT=Path(__file__).resolve().parents[1]
PHASES=list(product(range(8),range(8)))

def pixels(data):
    return [n for b in data for n in (b>>4,b&15)]

def pack(data):
    assert len(data)%2==0 and all(0<=v<16 for v in data)
    return bytes((a<<4)|b for a,b in zip(data[::2],data[1::2]))

def bounds(points):
    if not points:return None
    return [min(x for x,y in points),min(y for x,y in points),
            max(x for x,y in points),max(y for x,y in points)]

def cells(x,y,w,h,fx=0,fy=0):
    result=0
    for row in range((y+fy)//8,(y+fy+h-1)//8+1):
        for col in range((x+fx)//8,(x+fx+w-1)//8+1):
            assert -2<=col<6 and -2<=row<6
            result|=1<<((row+2)*8+col+2)
    return result

def opaque_cells(frame,fx,fy):
    return {(x+fx)//8+8*((y+fy)//8) for y in range(16)
            for x in range(16) if frame[y*16+x]}

def lz_encode(data):
    out=bytearray();i=0
    while i<len(data):
        best=distance=0
        for d in range(1,i+1):
            n=0
            while i+n<len(data) and data[i+n]==data[i+n-d]:n+=1
            if n>best:best,distance=n,d
        if best>=3:out+=bytes([127+distance,best]);i+=best
        else:assert data[i]<128;out.append(data[i]);i+=1
    return bytes(out)

def lz_decode(data):
    result=bytearray();i=0
    while i<len(data):
        token=data[i];i+=1
        if token<128:result.append(token)
        else:
            distance=(token&127)+1;length=data[i];i+=1
            assert 3<=length and distance<=len(result)
            for _ in range(length):result.append(result[-distance])
    assert len(result)==128
    return bytes(result)

def load_frames():
    source=(ROOT/'assets/car_sprites.c').read_text()
    body=source.split('const uint8_t rcproam_car_frame_pixels',1)[1].split('={',1)[1].split('};',1)[0]
    raw=bytes(int(v,16) for v in re.findall(r'0x([0-9a-fA-F]{2})',body))
    assert len(raw)==17*128
    compact=(ROOT/'assets/car_frames_compact.c').read_text()
    blob=bytes(int(v,16) for v in re.findall(r'0x([0-9a-fA-F]{2})',compact.split('rcproam_car_frames_lz[',1)[1].split('={',1)[1].split('};',1)[0]))
    offsets=list(map(int,compact.split('rcproam_car_frame_offsets[17] PROGMEM={',1)[1].split('}',1)[0].split(',')))+[len(blob)]
    for i in range(17):
        assert lz_decode(blob[offsets[i]:offsets[i+1]])==raw[i*128:(i+1)*128]
        assert lz_encode(raw[i*128:(i+1)*128])==blob[offsets[i]:offsets[i+1]]
    return [pixels(raw[i*128:(i+1)*128]) for i in range(17)],raw,len(blob)

def piece(frame,q,sx,sy):
    source=[frame[((q>>1)*8+y)*16+(q&1)*8+x] for y in range(8) for x in range(8)]
    shifted=[0]*64
    for y in range(8):
        for x in range(8):
            ink=source[y*8+x]
            if ink:
                assert 0<=x+sx<8 and 0<=y+sy<8
                shifted[(y+sy)*8+x+sx]=ink
    return dict(quadrant=q,bounds=bounds([(x,y) for y in range(8) for x in range(8) if source[y*8+x]]),
                shift=[sx,sy],offset=[(q&1)*8-sx,(q>>1)*8-sy],pixels=shifted)

def optimize(frame):
    options=[]
    for q in range(4):
        base=piece(frame,q,0,0);b=base['bounds']
        if b is None:
            options.append([(None,(0,)*64)]);continue
        choices=[]
        for sx in range(-b[0],8-b[2]):
            for sy in range(-b[1],8-b[3]):
                x=(q&1)*8-sx;y=(q>>1)*8-sy
                choices.append(((sx,sy),tuple(cells(x,y,8,8,fx,fy) for fx,fy in PHASES)))
        options.append(choices)
    best=None;selections=[];searched=0
    for combo in product(*options):
        counts=[(a|b|c|d).bit_count() for a,b,c,d in zip(*(v[1] for v in combo))]
        # Prefer smaller average, then smaller worst case. No runtime
        # phase-dependent metadata is assumed. Compare compression on ties.
        score=(sum(counts),max(counts))
        searched+=1
        if best is None or score<best:best=score;selections=[combo]
        elif score==best:selections.append(combo)
    best_data=None;result=None;tile_major_min=None
    for selection in selections:
        parts=[piece(frame,q,*shift) for q,(shift,_) in enumerate(selection) if shift is not None]
        rewritten=rewrite(parts)
        encoded=len(lz_encode(pack(rewritten)))
        # Empty pieces retain their slot in both layouts; omission is a
        # drawing decision and does not change the 128-byte decoder output.
        by_q={p['quadrant']:p['pixels'] for p in parts}
        tile_bytes=pack([v for q in range(4) for v in by_q.get(q,[0]*64)])
        tile_size=len(lz_encode(tile_bytes))
        tile_major_min=tile_size if tile_major_min is None else min(tile_major_min,tile_size)
        score=(encoded,sum(abs(v) for p in parts for v in p['shift']))
        if best_data is None or score<best_data:best_data=score;result=parts
    return result,searched,len(selections),tile_major_min

def rewrite(parts):
    rewritten=[0]*256
    for p in parts:
        q=p['quadrant']
        for y in range(8):
            for x in range(8):rewritten[((q>>1)*8+y)*16+(q&1)*8+x]=p['pixels'][y*8+x]
    return rewritten

def flipped(frame,flip_x,flip_y):
    return [frame[(15-y if flip_y else y)*16+(15-x if flip_x else x)] for y in range(16) for x in range(16)]

def flip_pieces(parts,flip_x,flip_y):
    result=[]
    for p in parts:
        x,y=p['offset']
        result.append(dict(offset=[8-x if flip_x else x,8-y if flip_y else y],
            pixels=[p['pixels'][(7-v if flip_y else v)*8+(7-u if flip_x else u)] for v in range(8) for u in range(8)]))
    return result

def validate(frame,parts,fx,fy):
    # A nonuniform existing framebuffer detects both erased backgrounds and
    # accidental overwrites where the packed rectangles overlap.
    origin=16;size=48
    old=[(i*13+i//size*7)%15+1 for i in range(size*size)];expected=old[:];actual=old[:]
    def put(canvas,x,y,ink):
        if ink:canvas[(y+origin+fy)*size+x+origin+fx]=ink
    for y in range(16):
        for x in range(16):put(expected,x,y,frame[y*16+x])
    buffers={};opaque_claimed=set()
    for p in parts:
        x,y=p['offset']
        for v in range(8):
            for u in range(8):
                key=((x+u+fx)//8,(y+v+fy)//8)
                if key not in buffers:
                    # Allocate/copy once per distinct destination cell, even
                    # when later pieces overlap this same cell.
                    tx,ty=key
                    buffers[key]=[old[(ty*8+b+origin)*size+tx*8+a+origin] for b in range(8) for a in range(8)]
                ink=p['pixels'][v*8+u]
                if ink:
                    opaque_claimed.add(key)
                    buffers[key][((y+v+fy)&7)*8+((x+u+fx)&7)]=ink
    for (tx,ty),tile in buffers.items():
        for b in range(8):
            for a in range(8):actual[(ty*8+b+origin)*size+tx*8+a+origin]=tile[b*8+a]
    assert actual==expected,'packing changed visible pixels or erased background'
    expected_cells={((x+fx)//8,(y+fy)//8) for y in range(16) for x in range(16) if frame[y*16+x]}
    assert opaque_claimed==expected_cells and opaque_claimed<=buffers.keys()
    return len(buffers)

def summary(rows,key):
    values=[r[key] for r in rows];hist=Counter(values);base=sum(r['original'] for r in rows)
    return dict(cases=len(values),mean=sum(values)/len(values),minimum=min(values),maximum=max(values),
        histogram=dict(sorted(hist.items())),saved_cells=base-sum(values),
        reduction_percent=100*(1-sum(values)/base),
        better_cases=sum(v<r['original'] for v,r in zip(values,rows)),
        worse_cases=sum(v>r['original'] for v,r in zip(values,rows)))

def pressure(rows,key):
    one=Counter(r[key] for r in rows);all_cars=Counter({0:1})
    for _ in range(4):
        nxt=Counter()
        for a,n in all_cars.items():
            for b,m in one.items():nxt[a+b]+=n*m
        all_cars=nxt
    total=sum(all_cars.values())
    return dict(mean_tiles=sum(k*n for k,n in all_cars.items())/total,
        probability_above_32=sum(n for k,n in all_cars.items() if k>32)/total,
        maximum=max(all_cars))

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--output',type=Path,default=ROOT/'build/sprite-packing')
    out=parser.parse_args().output;out.mkdir(parents=True,exist_ok=True);start=time.monotonic()
    rom=ROOT/'default/RcProAm.uze'
    rom_hash=hashlib.sha256(rom.read_bytes()).hexdigest() if rom.exists() else None
    frames,raw,current_lz_bytes=load_frames();packed=[];sources=[];searched=0
    # Regression examples independent of the car art: the proposed centered
    # 14x14 ball and a sprite with three completely transparent pieces.
    ball=[int((x-7.5)**2+(y-7.5)**2<=7**2) for y in range(16) for x in range(16)]
    ball_parts=[piece(ball,q,-1 if q%2==0 else 1,-1 if q<2 else 1) for q in range(4)]
    assert bounds([(p['offset'][0]+x,p['offset'][1]+y) for p in ball_parts for y in range(8) for x in range(8)])==[1,1,14,14]
    for fx,fy in PHASES:validate(ball,ball_parts,fx,fy)
    sparse=[0]*256;sparse[3*16+2]=5;sparse[6*16+5]=6
    sparse_parts,*_=optimize(sparse);assert len(sparse_parts)==1
    for fx,fy in PHASES:validate(sparse,sparse_parts,fx,fy)
    empty=[0]*256;empty_parts,*_=optimize(empty);assert not empty_parts
    for fx,fy in PHASES:assert validate(empty,empty_parts,fx,fy)==0
    packed_lz=0;tile_major_lz=0;prototype=[]
    for i,frame in enumerate(frames):
        parts,tried,tied,tile_size=optimize(frame);searched+=tried;packed.append(parts)
        rewritten=rewrite(parts);tile_major_lz+=tile_size
        compressed=lz_encode(pack(rewritten));assert lz_decode(compressed)==pack(rewritten)
        packed_lz+=len(compressed);prototype.append(pack(rewritten))
        sources.append(dict(frame=i,candidate_combinations=tried,optimal_cell_candidates=tied,pieces=parts,
            original_lz_bytes=len(lz_encode(raw[i*128:(i+1)*128])),packed_lz_bytes=len(compressed)))
        print('Frame',i,'searched',tried,'placements;',len(parts),'nonempty pieces',flush=True)
    table=(ROOT/'assets/car_orientations.h').read_text().split('car_orientation_tiles[CAR_ORIENTATIONS][CAR_META_TILES]',1)[1].split('};',1)[0]
    orientation_tiles=[list(map(int,v.split(','))) for v in re.findall(r'\{([\d, ]+)\}',table)]
    assert len(orientation_tiles)==64
    rows=[];reconstructed=0
    for orientation in range(64):
        folded=orientation&31;source=32-folded if folded>16 else folded
        assert source==min(orientation_tiles[orientation])//4
        flip_x=orientation>32;flip_y=16<orientation<=48
        frame=flipped(frames[source],flip_x,flip_y);parts=flip_pieces(packed[source],flip_x,flip_y)
        b=bounds([(x,y) for y in range(16) for x in range(16) if frame[y*16+x]])
        for fx,fy in PHASES:
            original=cells(0,0,16,16,fx,fy).bit_count()
            packed_count=validate(frame,parts,fx,fy);reconstructed+=1
            bbox=cells(b[0],b[1],b[2]-b[0]+1,b[3]-b[1]+1,fx,fy).bit_count()
            exact=len(opaque_cells(frame,fx,fy))
            assert exact<=packed_count<=original and exact<=bbox<=original
            rows.append(dict(orientation=orientation,source_frame=source,fine_x=fx,fine_y=fy,
                original=original,packed=packed_count,bounding_box=bbox,opaque_minimum=exact))
    metadata=[]
    for parts in packed:
        for q in range(4):
            p=next((v for v in parts if v['quadrant']==q),None)
            encoded=0x88 if p is None else ((p['shift'][0]&15)<<4)|(p['shift'][1]&15)
            if p is not None:
                signed=lambda v:v-16 if v&8 else v
                assert [signed(encoded>>4),signed(encoded&15)]==p['shift']
            metadata.append(encoded)
    report=dict(passed=True,rom_changed=False,hardware_tested=False,art_sha256=hashlib.sha256(raw).hexdigest(),
        source_frames=17,orientations=64,fine_scroll_phases=64,pixel_identity_cases=reconstructed,
        synthetic_cases=192,candidate_combinations_searched=searched,
        optimization='One fixed integer translation per 8x8 piece, exhaustive minimum sum of claimed cells over 64 fine-scroll phases; ties minimize worst case, then row-major LZ bytes, then total translation.',
        methods={k:summary(rows,k) for k in ['original','packed','bounding_box','opaque_minimum']},
        packed_vs_bounding_box=dict(saved_cells=sum(r['bounding_box']-r['packed'] for r in rows),
            better_cases=sum(r['packed']<r['bounding_box'] for r in rows),
            worse_cases=sum(r['packed']>r['bounding_box'] for r in rows)),
        four_disjoint_cars_model={k:pressure(rows,k) for k in ['original','packed','bounding_box','opaque_minimum']},
        model_assumptions='Uniform independent orientations and fine-scroll phases; four disjoint car footprints, no badges. Actual cars can share cells and have correlated phases. This is a capacity model, not an FPS or flicker measurement.',
        projected_flash_data=dict(original_lz_bytes=current_lz_bytes,packed_lz_bytes=packed_lz,
            independently_optimized_tile_major_lz_bytes=tile_major_lz,
            unchanged_frame_offset_bytes=34,packing_metadata_bytes=len(metadata),
            net_data_bytes=packed_lz+len(metadata)-current_lz_bytes,
            excludes='New claim/blit code, linker effects and additional runtime work; unlinked prototype only.'),
        metadata_format='17 frames x four pieces, one byte each: signed four-bit artwork shift X in high nibble, Y in low nibble; 0x88 means omit. Draw offset is original quadrant origin minus shift. Packed source remains row-major 16x16 4bpp; files are not linked into the ROM.',
        current_rom_sha256=rom_hash,
        source_details=sources,elapsed_seconds=time.monotonic()-start)
    (out/'analysis.json').write_text(json.dumps(report,indent=2)+'\n')
    with (out/'phases.csv').open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=list(rows[0]));writer.writeheader();writer.writerows(rows)
    (out/'packed-source.bin').write_bytes(b''.join(prototype))
    (out/'packing-metadata.bin').write_bytes(bytes(metadata))
    if rom_hash is not None:assert hashlib.sha256(rom.read_bytes()).hexdigest()==rom_hash
    print(json.dumps({k:report[k] for k in ['passed','pixel_identity_cases','methods','packed_vs_bounding_box','projected_flash_data','four_disjoint_cars_model']},indent=2))

if __name__=='__main__':main()
