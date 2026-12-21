#!/usr/bin/env python3
from pathlib import Path
import argparse,struct,json

RAW=(60800,15200,15200,30656)
MAX_SELECTOR_SOLOS=609

def unpack_rle(blob,need):
    out=bytearray(); i=0
    while len(out)<need:
        if i>=len(blob): raise ValueError('short RLE')
        c=blob[i]; i+=1
        if c<128:
            n=c+1
            if i+n>len(blob): raise ValueError('short literal')
            out+=blob[i:i+n]; i+=n
        else:
            n=c-127
            if i>=len(blob): raise ValueError('short run')
            out+=bytes([blob[i]])*n; i+=1
    if len(out)!=need: raise ValueError('RLE overrun')
    return bytes(out)

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('data',type=Path); a=ap.parse_args()
    d=a.data.read_bytes()
    if len(d)<32: raise SystemExit('short data')
    magic,ver,hs,es,count,doff,dataoff,_=struct.unpack_from('<4sHHHHII12s',d,0)
    if (magic,ver,hs,es,doff)!=(b'UZLP',15,32,258,32):
        raise SystemExit(f'expected resident UZLP v15/32/258, got {magic!r}/v{ver}/{hs}/{es}')
    if count<397 or count>MAX_SELECTOR_SOLOS+1 or dataoff!=32+258*count: raise SystemExit(f'bad count/dataoff {count}/{dataoff}')
    solo_count=count-1
    order=json.loads(Path(__file__).with_name('resident_order_pass70.json').read_text())['source_ids']
    sources=[]; titles=[]; max_end=dataoff; torus=0; maxh=(0,''); maxe=(0,''); trap_levels=trap_total=0; flinger_levels=flinger_total=catapult_total=steam_total=0
    for idx in range(count):
        e=d[32+idx*258:32+(idx+1)*258]
        title=e[:40].split(b'\0',1)[0].decode('ascii','replace'); titles.append(title)
        w=struct.unpack_from('<H',e,56)[0]; h=e[58]|(e[111]<<8)
        hc=e[70]; ec=e[71]; flags=e[72]; src=struct.unpack_from('<H',e,106)[0]; sources.append(src)
        if not w or not h or w>608 or h>200: raise SystemExit(f'level {idx} bad resident size {w}x{h}')
        if flags&6: torus+=1
        if hc>maxh[0]: maxh=(hc,title)
        if ec>maxe[0]: maxe=(ec,title)
        pv=e[144:240]
        if len(pv)!=96: raise SystemExit(f'level {idx} preview length')
        pal=e[240:256]
        if len(pal)!=16: raise SystemExit(f'level {idx} palette length')
        timer=struct.unpack_from('<H',e,256)[0]&0x7fff
        if idx<count-1 and timer!=0: raise SystemExit(f'level {idx} current-Lix solo unexpectedly timed: {timer}')
        if idx==count-1 and timer!=60: raise SystemExit(f'link level timer {timer}, expected 60')
        fixed={0:0x00,1:0x49,6:0xAD,7:0xFF,8:0x47,10:0x37,11:0x70,12:0xE9,15:0xB7}
        for pi,pvfix in fixed.items():
            if pal[pi]!=pvfix: raise SystemExit(f'level {idx} fixed palette slot {pi} changed')
        if len(set(pal))!=16: raise SystemExit(f'level {idx} palette contains duplicate DAC colors')
        blobs=[]
        for st,need in enumerate(RAW):
            off,ln=struct.unpack_from('<II',e,112+st*8)
            if off<dataoff or off+ln>len(d): raise SystemExit(f'level {idx} stream {st} bounds')
            max_end=max(max_end,off+ln); blobs.append(unpack_rle(d[off:off+ln],need))
        # Verify the prebuilt selector bitmap exactly matches the former AVR
        # center-sampling algorithm over the decompressed visual plane.
        want=bytearray(96); raw=blobs[0]
        for py in range(16):
            sy=min(h-1,((py*2+1)*h)//32)
            for px in range(48):
                sx=min(w-1,((px*2+1)*w)//96)
                v=raw[sy*304+(sx>>1)]; color=(v&15) if (sx&1) else (v>>4)
                if color!=1: want[py*6+(px>>3)]|=0x80>>(px&7)
        if pv!=bytes(want): raise SystemExit(f'level {idx} prebuilt preview mismatch')
        g=blobs[3][30400:30656]
        if g[:4]!=b'GR34' or g[6] not in (1,2,3): raise SystemExit(f'level {idx} gadget trailer')
        if g[6]==1 and g[7]!=0: raise SystemExit(f'level {idx} v1 gadget trigger byte')
        if g[6] in (2,3) and g[7]==0: raise SystemExit(f'level {idx} triggered gadget format missing occurrences')
        if g[4]!=hc or g[5]!=ec: raise SystemExit(f'level {idx} gadget count mismatch {g[4]}/{g[5]} vs {hc}/{ec}')
        base=8+g[4]*5+g[5]*4
        if g[6]==1:
            used=base
        elif g[6]==2:
            used=base+g[7]*6
            trap_levels+=1; trap_total+=g[7]
            for ti in range(g[7]):
                tx,ty,cool,last=struct.unpack_from('<HBBH',g,base+ti*6)
                if tx>=w or ty>=h or not cool or last!=0xffff:
                    raise SystemExit(f'level {idx} trap {ti} record invalid {tx},{ty},{cool},{last:#x}')
        else:
            occ=g[7]; counts=base+occ*5
            if counts+2>256: raise SystemExit(f'level {idx} v3 occurrence table overflow')
            behavior_count,state_count=g[counts],g[counts+1]
            if behavior_count>16 or state_count>16: raise SystemExit(f'level {idx} v3 behavior/state count {behavior_count}/{state_count}')
            used=counts+2+behavior_count*4+state_count*2
            local_munch=local_fling=0
            for ti in range(occ):
                packed,meta=struct.unpack_from('<IB',g,base+ti*5)
                tx=packed&0x3ff; ty=(packed>>10)&0xff; tw=((packed>>18)&31)+1; th=((packed>>23)&31)+1; kind=(packed>>28)&3
                if kind>2 or tx>=w or ty>=h or tw>32 or th>32:
                    raise SystemExit(f'level {idx} v3 occurrence {ti} invalid {(tx,ty,tw,th,kind,meta)}')
                bi=meta&15; si=meta>>4
                if bi>=behavior_count: raise SystemExit(f'level {idx} occurrence {ti} behavior {bi}>={behavior_count}')
                if kind in (0,2) and si>=state_count: raise SystemExit(f'level {idx} occurrence {ti} state {si}>={state_count}')
                if kind==0: local_munch+=1
                elif kind==1: local_fling+=1; steam_total+=1
                else: local_fling+=1; catapult_total+=1
            if local_munch: trap_levels+=1; trap_total+=local_munch
            if local_fling: flinger_levels+=1; flinger_total+=local_fling
            state_base=counts+2+behavior_count*4
            for si in range(state_count):
                if struct.unpack_from('<H',g,state_base+si*2)[0]!=0xffff:
                    raise SystemExit(f'level {idx} v3 state {si} not initially open')
        if used>256: raise SystemExit(f'level {idx} gadget records overflow: {used}')
    if sources[:len(order)]!=order: raise SystemExit(f'first {len(order)} Pass-70 selector source IDs changed')
    if sources[-1]!=0xffff or titles[-1]!='Invertislands': raise SystemExit('hidden link entry missing')
    if len(set(sources[:-1]))!=solo_count: raise SystemExit('duplicate solo source IDs')
    if maxh[0]<30 or maxe[0]<5: raise SystemExit(f'gadget stress coverage unexpectedly low: {maxh}/{maxe}')
    print(f'PASS UZLP v15 resident + optional timer: {solo_count} solo + link; {count*4} streams decode; torus={torus}; muncher levels={trap_levels}, munchers={trap_total}; flinger levels={flinger_levels}, flingers={flinger_total} (steam={steam_total}, catapult={catapult_total}); max hatch={maxh[0]} ({maxh[1]}), max exit={maxe[0]} ({maxe[1]}); level bytes={max_end}')

if __name__=='__main__': main()
