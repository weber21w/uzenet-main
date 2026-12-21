#!/usr/bin/env python3
"""Build the timer-capable UZLP v15 fully-resident 608x200 level pack.

Pass 34 deliberately trades the huge Pass-26+ streamed maps for deterministic
runtime timing. Every accepted level is exact half-scale and fits within the
608x200 resident canvas. The complete visual, solid, steel and trigger planes,
plus all hatch/exit records, are decompressed into SPI RAM before gameplay.

The first 561 solo sourceIndex entries preserve Pass 70's selector order so
EEPROM completion bits and last-level persistence stay stable. Pass 71 appends
newly compatible Catapult/Steam levels in source order. >60 populations,
missing assets, and maps whose half-scale dimensions exceed 608x200 remain
excluded.
"""
from pathlib import Path
import argparse, json, struct, sys, time
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parent))
import lix_source as lx

WORLD_W=608
WORLD_H=200
TILES_X=WORLD_W//8
TILES_Y=WORLD_H//8
HEADER=32
ENTRY=258
VERSION=15
GADGET_BYTES=256
SELECTOR_CACHE_CAPACITY=128000
SELECTOR_CACHE_ENTRY=210
MAX_SELECTOR_SOLOS=SELECTOR_CACHE_CAPACITY//SELECTOR_CACHE_ENTRY
LINK_SOURCE=0xffff


# Pass 45 keeps the colors used by runtime lemmings/effects stable and spends
# the remaining seven entries on level-specific artwork. Index 1 is the fixed
# transparent/sky color and is never considered for visible terrain pixels.
DEFAULT_DAC=(
    0x00,0x49,0x4B,0x60,0x55,0x53,0xAD,0xFF,
    0x47,0x27,0x37,0x70,0xE9,0x9C,0x9F,0xB7,
)
FIXED_PALETTE_SLOTS=(0,1,6,7,8,10,11,12,15)
ADAPTIVE_PALETTE_SLOTS=(2,3,4,5,9,13,14)
VISIBLE_FIXED_SLOTS=tuple(i for i in FIXED_PALETTE_SLOTS if i!=lx.SKY_INDEX)

def dac_rgb(v):
    return (
        ((v&7)*255+3)//7,
        ((((v>>3)&7)*255+3)//7),
        ((((v>>6)&3)*255+1)//3),
    )

DAC_RGB=np.asarray([dac_rgb(v) for v in range(256)],dtype=np.int16)

def color_distance(a,b):
    d=a.astype(np.int32)-b.astype(np.int32)
    return d[...,0]*d[...,0]*3+d[...,1]*d[...,1]*4+d[...,2]*d[...,2]*2

def nearest_dac(rgb,used):
    target=np.asarray(rgb,dtype=np.int16)
    d=color_distance(DAC_RGB,target)
    for v in used: d[v]=2**31-1
    return int(np.argmin(d))

def make_level_palette(visual,ink):
    rgb=np.asarray(visual,dtype=np.uint8)
    mask=np.asarray(ink,dtype=np.uint8)>0
    pixels=rgb[mask]
    pal=list(DEFAULT_DAC)
    if not len(pixels): return bytes(pal)

    colors,counts=np.unique(pixels.reshape(-1,3),axis=0,return_counts=True)
    colors=colors.astype(np.int16); counts=counts.astype(np.int64)
    fixed_rgb=np.asarray([dac_rgb(DEFAULT_DAC[i]) for i in VISIBLE_FIXED_SLOTS],dtype=np.int16)
    # Seed adaptive colors greedily from the highest weighted residual error.
    d=np.stack([color_distance(colors,c) for c in fixed_rgb],axis=1)
    bestd=d.min(axis=1)
    used=set(DEFAULT_DAC[i] for i in FIXED_PALETTE_SLOTS)
    adaptive=[]
    for _slot in ADAPTIVE_PALETTE_SLOTS:
        order=np.argsort(-(bestd.astype(np.int64)*counts))
        chosen=None
        for oi in order:
            v=nearest_dac(colors[int(oi)],used)
            if v not in used:
                chosen=v; break
        if chosen is None:
            chosen=next(v for v in range(256) if v not in used)
        adaptive.append(chosen); used.add(chosen)
        c=np.asarray(dac_rgb(chosen),dtype=np.int16)
        bestd=np.minimum(bestd,color_distance(colors,c))

    # A few deterministic Lloyd iterations improve shades while keeping all
    # centroids on colors the BBGGGRRR DAC can actually produce.
    for _ in range(4):
        full_slots=list(VISIBLE_FIXED_SLOTS)+list(ADAPTIVE_PALETTE_SLOTS)
        full_dac=[DEFAULT_DAC[i] for i in VISIBLE_FIXED_SLOTS]+adaptive
        full_rgb=np.asarray([dac_rgb(v) for v in full_dac],dtype=np.int16)
        dist=np.stack([color_distance(colors,c) for c in full_rgb],axis=1)
        assign=dist.argmin(axis=1)
        next_ad=[]
        used=set(DEFAULT_DAC[i] for i in FIXED_PALETTE_SLOTS)
        base=len(VISIBLE_FIXED_SLOTS)
        for ai,_slot in enumerate(ADAPTIVE_PALETTE_SLOTS):
            sel=np.nonzero(assign==(base+ai))[0]
            if len(sel):
                weights=counts[sel]
                mean=np.rint((colors[sel].astype(np.int64)*weights[:,None]).sum(axis=0)/weights.sum()).astype(np.int16)
                v=nearest_dac(mean,used)
            else:
                # Re-seed an empty cluster at the highest-error still-uncovered color.
                cur_rgb=np.asarray([dac_rgb(DEFAULT_DAC[i]) for i in VISIBLE_FIXED_SLOTS]+[dac_rgb(v) for v in next_ad],dtype=np.int16)
                dd=np.stack([color_distance(colors,c) for c in cur_rgb],axis=1).min(axis=1)
                v=nearest_dac(colors[int(np.argmax(dd.astype(np.int64)*counts))],used)
            next_ad.append(v); used.add(v)
        adaptive=next_ad

    for slot,v in zip(ADAPTIVE_PALETTE_SLOTS,adaptive): pal[slot]=v
    return bytes(pal)

def quantized_visual_fixed(visual,ink,palette):
    h,w=visual.height,visual.width
    rgb=np.asarray(visual,dtype=np.int16)
    mask=np.asarray(ink,dtype=np.uint8)>0
    best=np.zeros((h,w),dtype=np.uint8)
    bestd=np.full((h,w),2**31-1,dtype=np.int32)
    # Never map visible artwork to the transparent/sky slot.
    for pi in range(16):
        if pi==lx.SKY_INDEX: continue
        pr,pg,pb=dac_rgb(palette[pi])
        dr=rgb[:,:,0]-pr; dg=rgb[:,:,1]-pg; db=rgb[:,:,2]-pb
        d=dr.astype(np.int32)*dr*3 + dg.astype(np.int32)*dg*4 + db.astype(np.int32)*db*2
        take=d<bestd
        bestd[take]=d[take]; best[take]=pi
    best[~mask]=lx.SKY_INDEX
    fixed=np.full((WORLD_H,WORLD_W),lx.SKY_INDEX,dtype=np.uint8)
    fixed[:h,:w]=best
    packed=((fixed[:,0::2]<<4)|fixed[:,1::2]).astype(np.uint8)
    return packed.tobytes()


def tile_1bpp_fixed(im):
    h,w=im.height,im.width
    src=np.asarray(im,dtype=np.uint8)>0
    fixed=np.zeros((WORLD_H,WORLD_W),dtype=np.uint8)
    fixed[:h,:w]=src
    # ty, row, tx, col -> ty, tx, row, col
    tiles=fixed.reshape(TILES_Y,8,TILES_X,8).transpose(0,2,1,3)
    return np.packbits(tiles,axis=3,bitorder='big').reshape(-1).tobytes()


def trigger_2bpp_fixed(hazard,goals,w,h,wrap_x=False,wrap_y=False):
    src=np.asarray(hazard,dtype=np.uint8)&3
    fixed=np.zeros((WORLD_H,WORLD_W),dtype=np.uint8)
    fixed[:h,:w]=src
    # Broad historical prefilter around each center. World_ExitAt applies the
    # source-sized 6x6 resident rectangle; code 3 alone does not authorize exit.
    for gx,gy,_d in goals:
        for dy in range(-4,9):
            yy=gy+dy
            if wrap_y: yy%=h
            elif yy<0 or yy>=h: continue
            for dx in range(-3,5):
                xx=gx+dx
                if wrap_x: xx%=w
                elif xx<0 or xx>=w: continue
                fixed[yy,xx]=3
    tiles=fixed.reshape(TILES_Y,8,TILES_X,8).transpose(0,2,1,3)
    a=tiles[:,:,:,0:4]
    b=tiles[:,:,:,4:8]
    p0=((a[:,:,:,0]<<6)|(a[:,:,:,1]<<4)|(a[:,:,:,2]<<2)|a[:,:,:,3]).astype(np.uint8)
    p1=((b[:,:,:,0]<<6)|(b[:,:,:,1]<<4)|(b[:,:,:,2]<<2)|b[:,:,:,3]).astype(np.uint8)
    out=np.stack((p0,p1),axis=3)
    return out.reshape(-1).tobytes()


def gadget_blob(hatches,goals,traps=()):
    if len(hatches)>63 or len(goals)>31:
        raise RuntimeError('gadget count exceeds packed metadata')
    if len(traps)>255: raise RuntimeError('triggered trap count exceeds packed metadata')
    out=bytearray(b'GR34')
    # Preserve exact v1 bytes for every trap-free level. v2 adds one 6-byte
    # record per Muncher: center X, center Y, cooldown phyus, ready tick. The
    # final u16 is mutable resident SPI state and begins at zero on level load.
    out+=bytes((len(hatches),len(goals),2 if traps else 1,len(traps)))
    for x,y,d in hatches:
        out+=struct.pack('<HHb',x,y,d)
    for x,y,_d in goals:
        out+=struct.pack('<HH',x,y)
    for x,y,cooldown in traps:
        out+=struct.pack('<HBBH',x,y,cooldown,0xffff)
    if len(out)>GADGET_BYTES:
        raise RuntimeError(f'gadget blob {len(out)} > {GADGET_BYTES}')
    out+=b'\0'*(GADGET_BYTES-len(out))
    return bytes(out)


def gadget_blob_v3(hatches,goals,occurrences,behaviors,state_count):
    # The 3-byte runtime spatial hash stores up to two direct 6-bit occurrence
    # indices per tile. The 256-byte gadget trailer cannot physically fit more
    # than 63 five-byte occurrences anyway, so enforce that representation
    # limit explicitly rather than silently truncating a hash index.
    if len(hatches)>63 or len(goals)>31 or len(occurrences)>63:
        raise RuntimeError('v3 gadget count exceeds packed metadata')
    if len(behaviors)>16 or state_count>16:
        raise RuntimeError('v3 behavior/state count exceeds packed metadata')
    out=bytearray(b'GR34')
    out+=bytes((len(hatches),len(goals),3,len(occurrences)))
    for x,y,d in hatches: out+=struct.pack('<HHb',x,y,d)
    for x,y,_d in goals: out+=struct.pack('<HH',x,y)
    for x,y,w,h,kind,meta in occurrences:
        if not (0<=x<1024 and 0<=y<256 and 1<=w<=32 and 1<=h<=32 and 0<=kind<=2):
            raise RuntimeError(f'v3 occurrence out of range: {(x,y,w,h,kind,meta)}')
        packed=(x&0x3ff)|((y&0xff)<<10)|(((w-1)&31)<<18)|(((h-1)&31)<<23)|((kind&3)<<28)
        out+=struct.pack('<IB',packed,meta&0xff)
    out+=bytes((len(behaviors),state_count))
    for vx,vy,forward,cooldown in behaviors:
        out+=struct.pack('<bbBB',vx,vy,forward&1,cooldown&0xff)
    out+=b'\xff\xff'*state_count
    if len(out)>GADGET_BYTES:
        raise RuntimeError(f'v3 gadget blob {len(out)} > {GADGET_BYTES}')
    out+=b'\0'*(GADGET_BYTES-len(out))
    return bytes(out)


def source_dimensions(props):
    sw=max(1,props.get('SIZE_X',320)); sh=max(1,props.get('SIZE_Y',160))
    return round(sw*0.5),round(sh*0.5)


def candidate_info(root,path,source_index):
    parsed=lx.parse_level(path)
    props,placements,groups,hatches,goals,hazards=parsed
    flags,skills,scale,oi,orq,initial,required=lx.base_flags(props,groups,hatches,goals,hazards)
    if any(h[0].endswith('.T') for h in hazards) and not lx.unsupported_triggered_gadgets(root,hazards):
        flags&=~lx.FLAG_UNSUPPORTED_HAZARD
    if not lx.gadget_files_present(root,hatches,goals,hazards): flags|=lx.FLAG_MISSING_ASSET
    w,h=source_dimensions(props)
    reasons=lx.flag_names(flags&lx.CURATED_EXCLUDE_MASK)
    if w>WORLD_W or h>WORLD_H: reasons.append('size')
    trap_count=lx.lethal_trigger_count(root,hazards)
    has_flingers=any(name.endswith('.T') and lx.triggered_gadget_is_flinger(root,name) for name,_x,_y,_mods in hazards)
    if has_flingers and not (flags&lx.FLAG_MISSING_ASSET):
        try:
            occ,beh,state_count=lx.triggered_gadget_records(root,hazards,0.5,w,h,bool(props.get('TORUS_X',0)),bool(props.get('TORUS_Y',0)))
            v3bytes=8+len(hatches)*5+len(goals)*4+len(occ)*5+2+len(beh)*4+state_count*2
            if v3bytes>GADGET_BYTES: reasons.append('gadget-space')
        except Exception:
            reasons.append('gadget-space')
    elif 8+len(hatches)*5+len(goals)*4+trap_count*6>GADGET_BYTES:
        reasons.append('gadget-space')
    return dict(source_index=source_index,path=path,parsed=parsed,props=props,flags=flags,skills=skills,
                oi=oi,orq=orq,initial=initial,required=required,w=w,h=h,reasons=reasons)


def make_streams(root,ci):
    props,visual,ink,solid,steel,hazard,hazard_vis,w,h,scale,groups,hatches,goals,hazards,missing=lx.render_level(root,ci['path'],ci['parsed'])
    if missing: raise RuntimeError('render reported missing asset')
    if w!=ci['w'] or h!=ci['h'] or w>WORLD_W or h>WORLD_H:
        raise RuntimeError(f'unexpected rendered size {w}x{h}')
    tx=bool(props.get('TORUS_X',0)); ty=bool(props.get('TORUS_Y',0))
    ht=[lx.gadget_trigger(root,g,False,scale,w,h,tx,ty) for g in hatches]
    gt=[lx.gadget_trigger(root,g,True,scale,w,h,tx,ty) for g in goals]
    has_flingers=any(name.endswith('.T') and lx.triggered_gadget_is_flinger(root,name) for name,_x,_y,_mods in hazards)
    traps=lx.lethal_trigger_records(root,hazards,scale,w,h,tx,ty)
    if has_flingers:
        occ,beh,state_count=lx.triggered_gadget_records(root,hazards,scale,w,h,tx,ty)
        gadget=gadget_blob_v3(ht,gt,occ,beh,state_count)
    else:
        occ=[]; beh=[]; state_count=0
        gadget=gadget_blob(ht,gt,traps)
    palette=make_level_palette(visual,ink)
    raw0=quantized_visual_fixed(visual,ink,palette)
    raw1=tile_1bpp_fixed(solid)
    raw2=tile_1bpp_fixed(steel)
    raw3=trigger_2bpp_fixed(hazard,gt,w,h,tx,ty)+gadget
    assert len(raw0)==60800 and len(raw1)==15200 and len(raw2)==15200 and len(raw3)==30656
    streams=[lx.packbits(raw0),lx.packbits(raw1),lx.packbits(raw2),lx.packbits(raw3)]
    release=max(1,min(96,props.get('SPAWN_INTERVAL',10)))
    ploder=1 if props.get('EXPLODER2',0)!=0 else 0
    preview=lx.preview_1bpp(visual,ink)
    rec=dict(title=props.get('title',ci['path'].stem),author=props.get('author','Lix'),w=w,h=h,
             initial=ci['initial'],required=ci['required'],release=release,skills=ci['skills'],
             hatches=ht,goals=gt,traps=len(traps),flingers=sum(1 for z in occ if z[4] in (1,2)),ploder=ploder,torus_x=tx,torus_y=ty,
             source_index=ci['source_index'],preview=preview,palette=palette,time_limit=0)
    return rec,streams


def build_link(root):
    path=root/'levels/network/2p/hyperlodge/invertislands.txt'
    ci=candidate_info(root,path,LINK_SOURCE)
    # network maps aren't in level_paths, so base curation population semantics
    # don't apply: Lix's 30 is per player; MegaLemmings runs both 30-slot teams.
    props,visual,ink,solid,steel,hazard,hazard_vis,w,h,scale,groups,hatches,goals,hazards,missing=lx.render_level(root,path,ci['parsed'])
    if missing or (w,h)!=(480,152) or len(hatches)!=2 or len(goals)!=2:
        raise RuntimeError('Invertislands render mismatch')
    ht=[lx.gadget_trigger(root,g,False,scale,w,h,False,False) for g in hatches]
    gt=[lx.gadget_trigger(root,g,True,scale,w,h,False,False) for g in goals]
    palette=make_level_palette(visual,ink)
    raw=[quantized_visual_fixed(visual,ink,palette),tile_1bpp_fixed(solid),tile_1bpp_fixed(steel),
         trigger_2bpp_fixed(hazard,gt,w,h,False,False)+gadget_blob(ht,gt,())]
    streams=[lx.packbits(x) for x in raw]
    skills=[0]*14; skills[3]=skills[4]=skills[6]=99
    rec=dict(title='Invertislands',author='Hyperlodge',w=w,h=h,initial=60,required=0,release=4,
             skills=skills,hatches=ht,goals=gt,traps=0,ploder=0,torus_x=False,torus_y=False,source_index=LINK_SOURCE,
             preview=lx.preview_1bpp(visual,ink),palette=palette,time_limit=max(0,min(32767,props.get('SECONDS',60))))
    return rec,streams


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('lix_root',type=Path)
    ap.add_argument('output',type=Path)
    ap.add_argument('--manifest',type=Path)
    ap.add_argument('--order',type=Path,default=Path(__file__).with_name('resident_order_pass70.json'))
    a=ap.parse_args(); root=a.lix_root.resolve(); t0=time.time()

    paths=lx.level_paths(root)
    infos=[candidate_info(root,p,i) for i,p in enumerate(paths)]
    accepted={x['source_index']:x for x in infos if not x['reasons']}
    rejected=[x for x in infos if x['reasons']]
    order=json.loads(a.order.read_text())['source_ids']
    missing=[i for i in order if i not in accepted]
    if missing: raise SystemExit(f'preserved Pass-25 source ids no longer accepted: {missing[:8]}')
    ordered=order+[i for i in sorted(accepted) if i not in set(order)]
    if len(ordered)>MAX_SELECTOR_SOLOS:
        raise SystemExit(f'{len(ordered)} compatible solos exceed compact selector-cache capacity {MAX_SELECTOR_SOLOS}')
    solo_count=len(ordered)

    rows=[]
    for n,si in enumerate(ordered,1):
        ci=accepted[si]
        rec,streams=make_streams(root,ci)
        rows.append((rec,streams,'preserved' if n<=len(order) else 'added-flinger'))
        if n%25==0 or n==len(ordered):
            print(f'  rendered {n}/{len(ordered)}: {rec["title"][:38]}',flush=True)
    linkrec,linkstreams=build_link(root)
    rows.append((linkrec,linkstreams,'link'))

    count=len(rows); dataoff=HEADER+ENTRY*count; cursor=dataoff; entries=[]; payload=bytearray()
    manifest_levels=[]
    for idx,(rec,streams,kind) in enumerate(rows):
        info=[]
        for blob in streams:
            info.append((cursor,len(blob))); payload+=blob; cursor+=len(blob)
        entry=bytearray(lx.make_entry(rec,info))
        if len(entry)!=144 or len(rec['preview'])!=96 or len(rec['palette'])!=16: raise RuntimeError('v15 entry core size')
        entries.append(bytes(entry)+rec['preview']+rec['palette']+struct.pack('<H',rec.get('time_limit',0)))
        manifest_levels.append(dict(index=idx,title=rec['title'],source_index=rec['source_index'],kind=kind,
                                    width=rec['w'],height=rec['h'],hatches=len(rec['hatches']),exits=len(rec['goals']),traps=rec.get('traps',0),flingers=rec.get('flingers',0),
                                    torus_x=rec['torus_x'],torus_y=rec['torus_y'],time_limit_seconds=rec.get('time_limit',0),stream_sizes=[len(x) for x in streams]))
    header=struct.pack('<4sHHHHII12s',b'UZLP',VERSION,HEADER,ENTRY,count,HEADER,dataoff,b'\0'*12)
    a.output.write_bytes(header+b''.join(entries)+payload)
    mani=dict(magic='UZLP',version=VERSION,policy='pass71-resident-608x200-triggered-gadgets',solo_count=solo_count,count=count,
              preserved_solo_count=len(order),added_solo_count=solo_count-len(order),pack_bytes_without_music=a.output.stat().st_size,
              levels=manifest_levels,
              rejected=[dict(source_index=x['source_index'],title=x['props'].get('title',x['path'].stem),reasons=x['reasons'],width=x['w'],height=x['h']) for x in rejected])
    (a.manifest or a.output.with_suffix('.json')).write_text(json.dumps(mani,indent=2))
    print(f'PASS: UZLP v{VERSION} resident: {solo_count} solo + link, {a.output.stat().st_size} bytes before music, {time.time()-t0:.1f}s')

if __name__=='__main__': main()
