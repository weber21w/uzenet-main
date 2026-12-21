#!/usr/bin/env python3
from pathlib import Path
import re,struct
ROOT=Path(__file__).resolve().parents[1]
d=(ROOT/'default/MEGALEMM.DAT').read_bytes()
asm=(ROOT/'videoModeBumble/videoModeBumblecore.s').read_text()
vid=(ROOT/'video.c').read_text()
game=(ROOT/'game.c').read_text()
levels=(ROOT/'levels.c').read_text()
magic,ver,hs,es,count,doff,dataoff,_=struct.unpack_from('<4sHHHHII12s',d,0)
assert (magic,ver,hs,es,doff,dataoff)==(b'UZLP',15,32,258,32,32+258*count) and 470<=count<=610
fixed={0:0x00,1:0x49,6:0xAD,7:0xFF,8:0x47,10:0x37,11:0x70,12:0xE9,15:0xB7}
pals=[]
used_counts=[]
for i in range(count):
    e=d[32+i*258:32+(i+1)*258]
    pal=bytes(e[240:256]); pals.append(pal)
    assert len(set(pal))==16,(i,'duplicate palette entries')
    for slot,val in fixed.items(): assert pal[slot]==val,(i,slot,pal[slot],val)
    # Count palette indices actually present in the compressed resident visual.
    off,ln=struct.unpack_from('<II',e,112)
    blob=d[off:off+ln]; out=bytearray(); p=0
    while len(out)<60800:
        c=blob[p];p+=1
        if c<128:
            n=c+1;out+=blob[p:p+n];p+=n
        else:
            n=c-127;out+=bytes((blob[p],))*n;p+=1
    used=set()
    for b in out:
        used.add(b>>4);used.add(b&15)
    used_counts.append(len(used))
assert len(set(pals))>300, f'palettes are not meaningfully per-level: {len(set(pals))}'
assert max(used_counts)>=14, f'no level exercises most of 16-color palette: {max(used_counts)}'
assert 'Levels_GetPalette(Game_LevelIndex(),displayPalette)' in (ROOT/'main.c').read_text()
assert 'return selectorRead(index,LEVEL_PALETTE_OFFSET,dst,LEVEL_PALETTE_BYTES);' in levels
assert '.extern displayPalette' in asm and 'bumble_palette:' not in asm
# Six bitmap lookups: 2 each in SPI, SRAM and no-SPI paths.
assert asm.count('ld    r4, Z')==6, asm.count('ld    r4, Z')
assert asm.count('LD(2)+NOP keeps old LPM(3) cadence')==6
assert '__attribute__((aligned(16)))' in vid
# Adaptive indices must not be emitted by runtime foreground drawing aliases.
for bad in ('C_PURPLE=2','C_DARKGRAY=5','C_ORANGE=9','C_BLUE=13','C_PINK=14'):
    assert bad not in game,bad
print(f'PASS: UZLP v15 per-level palettes: {len(set(pals))}/{count} unique, max {max(used_counts)}/16 indices used; SRAM LD+NOP scanout')
