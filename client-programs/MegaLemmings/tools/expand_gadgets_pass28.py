#!/usr/bin/env python3
"""Pass 28: preserve v9 selector order, append newly gadget-compatible solos,
and convert resident hazard streams to v10 gadget trailers.
"""
from pathlib import Path
import argparse, json, struct, sys, time
sys.path.insert(0,str(Path(__file__).resolve().parent))
import build_level_pack as bp

HEADER=32; ENTRY=144; LINK_SOURCE=0xffff

def fixed_text(raw): return raw.split(b'\0',1)[0].decode('ascii','replace')

def parse_v9(path):
    blob=path.read_bytes()
    magic,ver,hs,es,count,doff,dataoff,_=struct.unpack_from('<4sHHHHII12s',blob,0)
    if (magic,ver,hs,es,doff)!=(b'UZLP',9,32,144,32): raise SystemExit('base must be UZLP v9')
    rows=[]; end=dataoff
    for i in range(count):
        e=bytearray(blob[HEADER+i*ENTRY:HEADER+(i+1)*ENTRY]); streams=[]
        for st in range(4):
            off,ln=struct.unpack_from('<II',e,112+st*8); streams.append(bytes(blob[off:off+ln])); end=max(end,off+ln)
        rows.append(dict(entry=e,source=struct.unpack_from('<H',e,106)[0],title=fixed_text(e[:40]),streams=streams))
    return rows,blob,end

def inline_gadgets(e):
    hc=e[70]; ec=e[71]; yhi=struct.unpack_from('<H',e,109)[0]
    hs=[]; gs=[]
    for i in range(min(hc,4)):
        o=78+i*4; x=struct.unpack_from('<H',e,o)[0]; y=e[o+2]|(((yhi>>(i*2))&3)<<8); d=struct.unpack_from('<b',e,o+3)[0]
        hs.append((x,y,d))
    for i in range(min(ec,4)):
        o=94+i*3; x=struct.unpack_from('<H',e,o)[0]; y=e[o+2]|(((yhi>>(8+i*2))&3)<<8)
        gs.append((x,y,1))
    if len(hs)!=hc or len(gs)!=ec: raise SystemExit('base v9 unexpectedly has >4 gadgets')
    return hs,gs

def convert_old(row):
    e=row['entry']; w=struct.unpack_from('<H',e,56)[0]; h=e[58]|(e[111]<<8); flags=e[72]
    hs,gs=inline_gadgets(e)
    torx=bool(flags&2); tory=bool(flags&4)
    streams=list(row['streams'])
    streams[3]=bp.merge_hazard_exit_stream(streams[3],hs,gs,w,h,torx,tory)
    return dict(entry=bytearray(e),source=row['source'],title=row['title'],streams=streams,kind='preserved')

def new_candidates(root,old_sources):
    paths=bp.level_paths(root); out=[]; skipped=[]
    for si,path in enumerate(paths):
        if si in old_sources: continue
        parsed=bp.parse_level(path); props,placements,groups,hatches,goals,hazards=parsed
        flags,skills,scale,oi,orq,initial,required=bp.base_flags(props,groups,hatches,goals,hazards)
        if not bp.gadget_files_present(root,hatches,goals,hazards): flags|=bp.FLAG_MISSING_ASSET
        if flags&bp.CURATED_EXCLUDE_MASK: continue
        try:
            props,visual,ink,solid,steel,hazard_map,hazard_vis,w,h,scale,groups,hatches,goals,hazards,missing=bp.render_level(root,path,parsed)
        except Exception as exc:
            skipped.append((si,str(path),str(exc))); continue
        if missing: flags|=bp.FLAG_MISSING_ASSET
        if flags&bp.CURATED_EXCLUDE_MASK: continue
        release=max(1,min(96,props.get('SPAWN_INTERVAL',10)))
        torx=bool(props.get('TORUS_X',0)); tory=bool(props.get('TORUS_Y',0))
        ht=[bp.gadget_trigger(root,item,False,scale,w,h,torx,tory) for item in hatches]
        gt=[bp.gadget_trigger(root,item,True,scale,w,h,torx,tory) for item in goals]
        ploder=1 if props.get('EXPLODER2',0)!=0 else 0
        streams=[bp.visual_chunk_stream(visual,ink,torx,tory),bp.packbits(bp.solid_tile_bytes(solid)),bp.sparse_steel_stream(steel),bp.hazard_gadget_stream(hazard_map,hazard_vis,ht,gt,w,h,torx,tory)]
        rec=dict(title=props.get('title',path.stem),author=props.get('author','Lix'),w=w,h=h,initial=initial,required=required,
                 release=release,skills=skills,hatches=ht,goals=gt,ploder=ploder,torus_x=torx,torus_y=tory,
                 source_index=si)
        e=bytearray(bp.make_entry(rec,[(0,len(x)) for x in streams]))
        out.append(dict(entry=e,source=si,title=rec['title'],streams=streams,kind='added',hatches=len(ht),exits=len(gt),w=w,h=h))
        print(f"ADD {len(out):2d}: src={si:3d} {rec['title'][:42]:42s} h={len(ht):2d} e={len(gt):2d} {sum(map(len,streams)):6d} B",flush=True)
    return out,skipped

def write_v10(rows,out):
    dataoff=HEADER+ENTRY*len(rows); cursor=dataoff; entries=[]; payload=bytearray()
    for r in rows:
        e=bytearray(r['entry'])
        for st,b in enumerate(r['streams']):
            struct.pack_into('<II',e,112+st*8,cursor,len(b)); payload+=b; cursor+=len(b)
        entries.append(e)
    head=struct.pack('<4sHHHHII12s',b'UZLP',10,HEADER,ENTRY,len(rows),HEADER,dataoff,b'\0'*12)
    out.write_bytes(head+b''.join(entries)+payload)

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('base',type=Path); ap.add_argument('lix_root',type=Path); ap.add_argument('output',type=Path); ap.add_argument('--manifest',type=Path)
    a=ap.parse_args(); t=time.time(); base,blob,end=parse_v9(a.base)
    if base[-1]['source']!=LINK_SOURCE: raise SystemExit('base link entry must be last')
    old_solos=base[:-1]; oldset={r['source'] for r in old_solos}
    converted=[convert_old(r) for r in old_solos]
    adds,skipped=new_candidates(a.lix_root.resolve(),oldset)
    link=convert_old(base[-1]); link['kind']='link'
    rows=converted+sorted(adds,key=lambda r:r['source'])+[link]
    write_v10(rows,a.output)
    mani={'magic':'UZLP','version':10,'policy':'pass28-spi-gadgets','solo_count':len(rows)-1,'preserved_solo_count':len(converted),'added_solo_count':len(adds),'count':len(rows),'pack_bytes_without_music':a.output.stat().st_size,
          'levels':[{'index':i,'title':r['title'],'source_index':r['source'],'kind':r['kind'],'hatches':r.get('hatches'),'exits':r.get('exits')} for i,r in enumerate(rows)],'render_skips':skipped}
    (a.manifest or a.output.with_suffix('.json')).write_text(json.dumps(mani,indent=2)+'\n')
    print(f'PASS: v10 preserved {len(converted)} solo + {len(adds)} gadget additions = {len(rows)-1} solo + link; {a.output.stat().st_size} bytes; {time.time()-t:.1f}s')
if __name__=='__main__': main()
