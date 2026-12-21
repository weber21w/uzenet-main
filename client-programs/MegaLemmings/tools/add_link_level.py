#!/usr/bin/env python3
"""Append hidden 30+30 Invertislands to a solo UZLP v10 pack."""
from pathlib import Path
import argparse,struct,sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import build_level_pack as bp
HEADER=32; ENTRY=144; LINK_SOURCE=0xffff

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('input',type=Path); ap.add_argument('lix_root',type=Path); ap.add_argument('output',type=Path); a=ap.parse_args()
    src=a.input.read_bytes(); magic,ver,hs,es,count,doff,dataoff,_=struct.unpack_from('<4sHHHHII12s',src,0)
    if (magic,ver,hs,es,doff)!=(b'UZLP',10,32,144,32) or dataoff!=HEADER+ENTRY*count: raise SystemExit('expected solo UZLP v10')
    entries=[]; level_end=dataoff
    for i in range(count):
        e=bytearray(src[HEADER+i*ENTRY:HEADER+(i+1)*ENTRY])
        if struct.unpack_from('<H',e,106)[0]==LINK_SOURCE: raise SystemExit('already has link entry')
        for st in range(4):
            off,ln=struct.unpack_from('<II',e,112+st*8); level_end=max(level_end,off+ln)
        entries.append(e)
    old_payload=src[dataoff:level_end]
    root=a.lix_root.resolve(); path=root/'levels/network/2p/hyperlodge/invertislands.txt'; parsed=bp.parse_level(path)
    props,visual,ink,solid,steel,hazard,hvis,w,h,scale,groups,hatches,goals,hazards,missing=bp.render_level(root,path,parsed)
    if missing or (w,h)!=(480,152) or len(hatches)!=2 or len(goals)!=2: raise SystemExit('Invertislands render incomplete')
    ht=[bp.gadget_trigger(root,x,False,scale,w,h) for x in hatches]
    gt=[bp.gadget_trigger(root,x,True,scale,w,h) for x in goals]
    streams=[bp.visual_chunk_stream(visual,ink),bp.packbits(bp.solid_tile_bytes(solid)),bp.sparse_steel_stream(steel),bp.hazard_gadget_stream(hazard,hvis,ht,gt,w,h)]
    skills=[0]*14; skills[3]=skills[4]=skills[6]=99
    rec=dict(title='Invertislands',author='Hyperlodge',w=w,h=h,initial=60,required=0,release=4,skills=skills,hatches=ht,goals=gt,ploder=0,source_index=LINK_SOURCE)
    new_count=count+1; shift=ENTRY; new_dataoff=HEADER+ENTRY*new_count
    for e in entries:
        for st in range(4):
            o=112+st*8; off,ln=struct.unpack_from('<II',e,o); struct.pack_into('<II',e,o,off+shift,ln)
    cursor=new_dataoff+len(old_payload); info=[]; add=bytearray()
    for b in streams: info.append((cursor,len(b))); add+=b; cursor+=len(b)
    entries.append(bytearray(bp.make_entry(rec,info)))
    head=struct.pack('<4sHHHHII12s',b'UZLP',10,32,144,new_count,32,new_dataoff,b'\0'*12)
    out=head+b''.join(entries)+old_payload+add; a.output.write_bytes(out)
    print(f'PASS: UZLP v10 {count} solo + Invertislands; {len(out)} bytes before music')
if __name__=='__main__': main()
