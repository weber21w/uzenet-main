#!/usr/bin/env python3
"""Upgrade current resident UZLP v14/256 to v15/258 optional timers.

Existing current-Lix solo levels remain untimed (0). The hidden link level
(sourceIndex 0xffff) receives the documented 60-second Invertislands limit.
All absolute level-stream offsets and an already-appended UZMU music directory
are shifted so the dependency remains self-contained.
"""
from pathlib import Path
import argparse,struct

OLD_VER,OLD_ENTRY=14,256
NEW_VER,NEW_ENTRY=15,258
HEADER=32

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('src',type=Path)
    ap.add_argument('dst',type=Path,nargs='?')
    a=ap.parse_args(); dst=a.dst or a.src
    b=a.src.read_bytes()
    if len(b)<HEADER: raise SystemExit('short pack')
    magic,ver,hs,es,count,doff,dataoff,res=struct.unpack_from('<4sHHHHII12s',b,0)
    if (magic,ver,hs,es,doff)!=(b'UZLP',OLD_VER,HEADER,OLD_ENTRY,HEADER):
        raise SystemExit(f'expected UZLP v{OLD_VER}/32/{OLD_ENTRY}')
    old_dataoff=HEADER+OLD_ENTRY*count
    if dataoff!=old_dataoff: raise SystemExit('unexpected old data offset')
    delta=(NEW_ENTRY-OLD_ENTRY)*count
    new_dataoff=old_dataoff+delta
    entries=[]; level_end=old_dataoff
    for i in range(count):
        e=bytearray(b[HEADER+i*OLD_ENTRY:HEADER+(i+1)*OLD_ENTRY])
        if len(e)!=OLD_ENTRY: raise SystemExit('short directory')
        for st in range(4):
            o=112+st*8
            off,ln=struct.unpack_from('<II',e,o)
            struct.pack_into('<I',e,o,off+delta)
            level_end=max(level_end,off+ln)
        src=struct.unpack_from('<H',e,106)[0]
        timer=60 if src==0xffff else 0
        entries.append(bytes(e)+struct.pack('<H',timer))
    suffix=bytearray(b[old_dataoff:])
    # If UZMU is present after the level streams, its directory offsets are
    # absolute dependency offsets and need the same shift.
    old_music=level_end
    rel=old_music-old_dataoff
    if 0<=rel<=len(suffix)-16 and suffix[rel:rel+4]==b'UZMU':
        magic,mver,mhs,mes,mcount,mdoff,mdatarel=struct.unpack_from('<4sBBBBII',suffix,rel)
        if (mver,mhs,mes)==(1,16,12):
            for i in range(mcount):
                pos=rel+mdoff+i*mes
                off=struct.unpack_from('<I',suffix,pos)[0]
                struct.pack_into('<I',suffix,pos,off+delta)
    header=struct.pack('<4sHHHHII12s',b'UZLP',NEW_VER,HEADER,NEW_ENTRY,count,HEADER,new_dataoff,res)
    dst.write_bytes(header+b''.join(entries)+suffix)
    print(f'PASS: UZLP v{OLD_VER}/{OLD_ENTRY} -> v{NEW_VER}/{NEW_ENTRY}; +{delta} bytes; {count} entries')

if __name__=='__main__': main()
