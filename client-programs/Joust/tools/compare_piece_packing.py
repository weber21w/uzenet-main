"""Read-only comparison of native source-cell packing; never changes the ROM.

Cost is the instructions inside the existing AVR pair-span kernels, excluding
C setup, row lookup, coverage/admission, offset decoding and metadata fetches.
Positions are uniformly weighted, not a captured gameplay distribution.
"""
import argparse,hashlib,json,re,contextlib,io
from collections import Counter
from functools import lru_cache
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
BANKS=('Actors','RidersEggs','LargeEffects','Hud')
LIMITS=(96,59,72,50)
KEYS=('span_calls','pair_iterations','transparent_pairs','partial_pairs','full_pairs','source_reads','span_cycles')

def tiles():
    text=(ROOT/'generated/joust_uzebox_asset_banks.h').read_text();banks=[]
    for name,limit in zip(BANKS,LIMITS):
        raw=re.search(r'\bJoustUzeboxTileBank'+name+r'\[\][^{]*\{(.*?)\};',text,re.S)[1]
        raw=re.sub(r'/\*.*?\*/','',raw,flags=re.S)
        data=[int(v,16) for v in re.findall(r'0x([0-9a-fA-F]+)',raw)]
        start=0 if name=='Hud' else 32*32;data=data[start:start+limit*32];assert len(data)==limit*32
        banks.append([tuple(n for byte in data[i:i+32] for n in (byte&15,byte>>4)) for i in range(0,len(data),32)])
    return banks

def frames():
    text=(ROOT/'uzebox/joust_uzebox_assets.c').read_text();result=[]
    constants={name:int(value,0) for name,value in re.findall(r'^#define (\w+) (0x[0-9A-Fa-f]+|\d+)u?\b',(ROOT/'include/joust7800_view.h').read_text(),re.M)}
    def number(value):return constants[value] if value in constants else int(value.rstrip('uU'),0)
    for line in text.splitlines():
        m=re.match(r'\s*SPRITE_ASSET\((.*)\),?$',line)
        if not m:continue
        fields=[v.strip() for v in m[1].split(',')];assert len(fields)==10
        name=fields[0].replace('JoustViewSpriteId_','',1)
        bank={'JOUST_UZEBOX_ASSET_BANK_ACTORS':0,'JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS':1,'JOUST_UZEBOX_ASSET_BANK_LARGE_EFFECTS':2,'JOUST_UZEBOX_ASSET_BANK_HUD':3}[fields[3]]
        count,base,stride,cols,rows=map(number,(fields[2],fields[4],fields[5],fields[6],fields[7]))
        # Exactly match the production native descriptor's shared enemy mount.
        if bank==0 and base>=0x60:base=0x60
        if bank!=3:base-=32
        for index in range(count):
            cells=[(base+index*stride+y*cols+x,x*8,y*8) for y in range(rows) for x in range(cols)]
            result.append(dict(name=name,index=index,bank=bank,width=cols*8,height=rows*8,cells=cells))
    assert len({r['name'] for r in result})==20
    return result

def bounds(tile):
    points=[(i&7,i>>3) for i,v in enumerate(tile) if v!=15]
    if not points:return None
    return min(x for x,y in points),min(y for x,y in points),max(x for x,y in points),max(y for x,y in points)

@lru_cache(None)
def shifted(tile,sx,sy):
    out=[15]*64
    for i,v in enumerate(tile):
        if v==15:continue
        x,y=(i&7)+sx,(i>>3)+sy;assert 0<=x<8 and 0<=y<8
        out[y*8+x]=v
    return tuple(out)

def blend_cycles(pair):
    # JOUST_BLEND_ASM includes destination advance. Partial halves differ
    # because the high-transparent path has one extra test and jump.
    if pair==(15,15):return 5
    if pair[0]==15:return 25
    if pair[1]==15:return 30
    return 20

@lru_cache(None)
def row_work(row,dx,flip):
    if flip:row=row[::-1]
    total=[0]*len(KEYS)
    for right in (0,1):
        start=max(dx,8*right);end=min(dx+8,8*(right+1))
        if start>=end or not any(row[x-dx]!=15 for x in range(start,end)):continue
        pairs=[tuple(row[x-dx] if dx<=x<dx+8 else 15 for x in (p*2,p*2+1)) for p in range(start//2,(end+1)//2)]
        count=len(pairs);transparent=sum(pair==(15,15) for pair in pairs)
        partial=sum((pair[0]==15) != (pair[1]==15) for pair in pairs)
        full=count-transparent-partial
        if not dx&1:
            reads=count;cycles=sum(9+flip+blend_cycles(pair) for pair in pairs)-1
        else:
            leftcut=not right;rightcut=bool(right);iterations=count-rightcut
            reads=(not leftcut)+iterations
            cycles=(4 if leftcut else 9+flip)+3
            cycles+=3 if not iterations else 2+sum(17+flip+blend_cycles(pair) for pair in pairs[:iterations])-1
            cycles+=6+blend_cycles(pairs[-1]) if rightcut else 3
        values=(1,count,transparent,partial,full,reads,cycles)
        total=[a+b for a,b in zip(total,values)]
    return tuple(total)

@lru_cache(None)
def cell_work(tile,dx,flip):
    return tuple(sum(values) for values in zip(*(row_work(tile[y*8:y*8+8],dx,flip) for y in range(8))))

def best_shift(tile):
    box=bounds(tile)
    if box is None:return (0,0)
    x0,y0,x1,y1=box
    options=[]
    # Y translation cannot change work after the current empty-row pruning;
    # every legal Y shift ties. Prefer zero to avoid unnecessary offsets.
    for sx in range(-x0,8-x1):
        art=shifted(tile,sx,0)
        cycles=sum(cell_work(art,(dx+(-sx if not flip else sx))&7,flip)[-1] for flip in (0,1) for dx in range(8))
        options.append((cycles,abs(sx),sx))
    return min(options)[2],0

def policy_offsets(banks,all_frames,policy):
    offsets={};conflicts=[]
    for frame in all_frames:
        bank=frame['bank']
        for cell,x,y in frame['cells']:
            tile=banks[bank][cell];box=bounds(tile)
            if not box:continue
            if policy=='original':offset=(0,0)
            elif policy=='best_static':offset=best_shift(tile)
            else:
                x0,y0,x1,y1=box
                sx=0 if frame['width']==8 else -x0 if x==0 else 7-x1
                sy=0 if frame['height']==8 else -y0 if y==0 else 7-y1
                offset=(sx,sy)
            key=(bank,cell)
            if key in offsets and offsets[key]!=offset:conflicts.append((key,offsets[key],offset))
            offsets[key]=offset
    assert not conflicts,('Per-frame offsets need expanded descriptors',conflicts)
    return offsets

def paint(frame,banks,offsets,x,y,flip):
    pixels={};visits=0;work=[0]*len(KEYS);pieces=0;rectangles=set()
    for cell,cx,cy in frame['cells']:
        tile=banks[frame['bank']][cell]
        if not bounds(tile):continue
        pieces+=1;sx,sy=offsets.get((frame['bank'],cell),(0,0));art=shifted(tile,sx,sy)
        px=(frame['width']-8-cx+sx if flip else cx-sx)+x;py=cy-sy+y
        touched=set()
        for yy in range(8):
            row=art[yy*8:yy*8+8]
            if flip:row=row[::-1]
            for xx,value in enumerate(row):
                if value==15:continue
                point=(px+xx,py+yy);pixels[point]=value;touched.add((point[0]//8,point[1]//8))
        visits+=len(touched)
        for yy in range(py//8,(py+7)//8+1):
            for xx in range(px//8,(px+7)//8+1):rectangles.add((xx,yy))
        work=[a+b for a,b in zip(work,cell_work(art,px&7,flip))]
    cells={(px//8,py//8) for px,py in pixels}
    metrics=dict(zip(KEYS,work));metrics.update(unique_ram_cells=len(cells),destination_visits=visits,repeated_visits=visits-len(cells),nonempty_pieces=pieces,nominal_rectangle_cells=len(rectangles))
    return pixels,metrics

def storage(banks,offsets):
    unique=[];rows=set();bank_rows=[];header=[]
    for bank,tileset in enumerate(banks):
        cells=set()
        for index,tile in enumerate(tileset):
            if bounds(tile):cells.add(shifted(tile,*offsets.get((bank,index),(0,0))))
        unique.append(len(cells));own={t[y*8:y*8+8] for t in cells for y in range(8)};bank_rows.append(len(own));rows.update(own)
        name='JoustUzeboxTileBank'+BANKS[bank]
        own=sorted(own);indices={row:n for n,row in enumerate(own)}
        packed=[row[x]|(row[x+1]<<4) for row in own for x in range(0,8,2)]
        mapping=[indices[t[y*8:y*8+8]] for t in sorted(cells) for y in range(8)]
        header.extend((f'static const unsigned char {name}[] PROGMEM={{'+','.join(f'0x{v:02x}' for v in packed)+'};',f'const unsigned char {name}Rows[] PROGMEM={{'+','.join(map(str,mapping))+'};',f'const unsigned char {name}Coverage[] PROGMEM={{0}};'))
    # Same row-map, coverage partition, work and vertical formats as production.
    asset_bytes=sum(unique)*26+len(rows)*5+sum(map(len,banks))
    extra_offsets=0 if all(s==(0,0) for s in offsets.values()) else sum(map(len,banks))
    from share_native_rows import share
    log=io.StringIO()
    try:
        with contextlib.redirect_stdout(log):share('\n'.join(header))
        windows=json.loads(re.search(r'bank spans (\[[^\]]+\])',log.getvalue())[1]);layout=True
    except ValueError:windows=None;layout=False
    return dict(unique_tiles=unique,global_unique_rows=len(rows),bank_unique_rows=bank_rows,asset_bytes_before_offsets=asset_bytes,extra_offset_bytes=extra_offsets,asset_bytes_with_offsets=asset_bytes+extra_offsets,tile_index_limit_ok=all(n<=64 for n in unique),row_window_layout_ok=layout,bank_row_window_spans=windows,note='Excludes pointer tables/alignment/code. Offset model: one packed signed-XY byte per original source index; all native subset tiles retained. Actual shared-row layout search checked.')

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--out',type=Path,default=ROOT/'default/native/piece-packing-comparison');args=parser.parse_args()
    banks=tiles();all_frames=frames();policies=('original','inward','best_static');offsets={p:policy_offsets(banks,all_frames,p) for p in policies}
    totals={p:Counter() for p in policies};groups={p:{} for p in policies};per_frame=[];cases=0
    for frame in all_frames:
        sums={p:Counter() for p in policies}
        for flip in (0,1):
            for y in range(8):
                for x in range(8):
                    original,base=paint(frame,banks,offsets['original'],x,y,flip)
                    for policy in policies:
                        if policy=='original':pixels,metrics=original,base
                        else:pixels,metrics=paint(frame,banks,offsets[policy],x,y,flip)
                        assert pixels==original,(frame['name'],frame['index'],policy,x,y,flip,'pixels')
                        for key in ('unique_ram_cells','destination_visits','repeated_visits','span_calls','partial_pairs','full_pairs','nonempty_pieces'):
                            assert metrics[key]==base[key],(frame['name'],frame['index'],policy,x,y,flip,key)
                        sums[policy].update(metrics)
                    cases+=1
        for policy in policies:
            totals[policy].update(sums[policy]);groups[policy].setdefault(frame['name'],Counter()).update(sums[policy])
        per_frame.append(dict(name=frame['name'],frame=frame['index'],metrics={p:dict(sums[p]) for p in policies}))
        print('compared',frame['name'],frame['index'],flush=True)
    report=dict(frames=len(all_frames),categories=20,positions_and_flips_per_frame=128,frame_cases=cases,policies=policies,pixel_mismatches=0,ram_cell_mismatches=0,destination_visit_mismatches=0,span_call_mismatches=0,production_changed=False,weights='Uniform all frames, all 8x8 offsets, both horizontal flips; no screen clipping/background patches/tint kernel',cycle_scope=__doc__,metrics={p:dict(totals[p]) for p in policies},groups={p:{g:dict(v) for g,v in groups[p].items()} for p in policies},storage={p:storage(banks,offsets[p]) for p in policies},per_frame=per_frame)
    report['normal_kernel_metrics']={p:dict(sum((v for name,v in groups[p].items() if name!='Flame'),Counter())) for p in policies}
    report['source_sha256']={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in ('generated/joust_uzebox_asset_banks.h','uzebox/joust_uzebox_assets.c','tools/native_mode13_compositor.c','tools/native_mode13_span_avr.h')}
    base=report['normal_kernel_metrics']['original'];base_bytes=report['storage']['original']['asset_bytes_with_offsets'];summary=[]
    for policy in policies:
        row=report['normal_kernel_metrics'][policy];delta=base['span_cycles']-row['span_cycles']
        summary.append(dict(policy=policy,normal_span_cycle_savings_percent=round(100*delta/base['span_cycles'],4),normal_span_cycles_saved=delta,cycles_saved_per_nonempty_piece=round(delta/base['nonempty_pieces'],4),extra_asset_bytes=report['storage'][policy]['asset_bytes_with_offsets']-base_bytes,ram_tiles_saved=0,destination_visits_saved=0,span_calls_saved=0))
    report['summary']=summary
    report['production_rom_sha256']=hashlib.sha256((ROOT/'default/JOUST78.UZE').read_bytes()).hexdigest()
    args.out.mkdir(parents=True,exist_ok=True);(args.out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('frames','frame_cases','metrics','normal_kernel_metrics','storage')},indent=2))

if __name__=='__main__':main()
