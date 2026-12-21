#!/usr/bin/env python3
"""Upgrade resident UZLP v12/144 to Pass-39 v13/240 selector previews.

The 96-byte 48x16 1bpp thumbnail is derived exactly as the old AVR runtime did:
center-sample the authored width/height from the decompressed fixed 608x200 4bpp
visual plane and mark every non-sky (palette index 1) sample. Stream payloads are
copied byte-for-byte; only their absolute offsets move because the directory grows.
The existing music tail is intentionally discarded; run build_music_pack.py next
so its absolute stream offsets are regenerated for the new level-pack end.
"""
from pathlib import Path
import argparse,struct

HEADER=32; OLD_ENTRY=144; NEW_ENTRY=240; COUNT_EXPECTED=470
RAW_VISUAL=60800; WORLD_STRIDE=304; PW=48; PH=16; PSTRIDE=6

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
            out+=bytes((blob[i],))*n; i+=1
    if len(out)!=need: raise ValueError('RLE overrun')
    return bytes(out)

def preview(raw,w,h):
    out=bytearray(PSTRIDE*PH)
    for py in range(PH):
        sy=min(h-1,((py*2+1)*h)//(PH*2))
        row=sy*WORLD_STRIDE
        for px in range(PW):
            sx=min(w-1,((px*2+1)*w)//(PW*2))
            v=raw[row+(sx>>1)]
            color=(v&15) if (sx&1) else (v>>4)
            if color!=1:
                out[py*PSTRIDE+(px>>3)] |= 0x80>>(px&7)
    return bytes(out)

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('src',type=Path); ap.add_argument('dst',type=Path)
    a=ap.parse_args(); d=a.src.read_bytes()
    magic,ver,hs,es,count,doff,dataoff,_=struct.unpack_from('<4sHHHHII12s',d,0)
    if (magic,ver,hs,es,doff)!=(b'UZLP',12,HEADER,OLD_ENTRY,HEADER):
        raise SystemExit(f'expected v12/32/144, got {magic!r}/v{ver}/{hs}/{es}')
    if count!=COUNT_EXPECTED or dataoff!=HEADER+OLD_ENTRY*count: raise SystemExit('unexpected v12 directory')
    old_end=dataoff; entries=[]; previews=[]
    for i in range(count):
        e=bytearray(d[HEADER+i*OLD_ENTRY:HEADER+(i+1)*OLD_ENTRY])
        w=struct.unpack_from('<H',e,56)[0]; h=e[58]|(e[111]<<8)
        off,ln=struct.unpack_from('<II',e,112)
        old_end=max(old_end,max(struct.unpack_from('<II',e,112+s*8)[0]+struct.unpack_from('<II',e,112+s*8)[1] for s in range(4)))
        raw=unpack_rle(d[off:off+ln],RAW_VISUAL)
        previews.append(preview(raw,w,h)); entries.append(e)
    delta=(NEW_ENTRY-OLD_ENTRY)*count
    new_dataoff=HEADER+NEW_ENTRY*count
    out_entries=[]
    for e,pv in zip(entries,previews):
        for s in range(4):
            pos=112+s*8; off,ln=struct.unpack_from('<II',e,pos)
            struct.pack_into('<II',e,pos,off+delta,ln)
        out_entries.append(bytes(e)+pv)
    header=struct.pack('<4sHHHHII12s',b'UZLP',13,HEADER,NEW_ENTRY,count,HEADER,new_dataoff,b'\0'*12)
    payload=d[dataoff:old_end]
    a.dst.write_bytes(header+b''.join(out_entries)+payload)
    print(f'PASS: v12 -> v13: {count} prebuilt 96-byte previews; level bytes {old_end} -> {len(header)+sum(map(len,out_entries))+len(payload)}')
if __name__=='__main__': main()
