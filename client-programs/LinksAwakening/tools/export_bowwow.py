"""Reuse original following Bow-Wow OAM frames in the overworld program."""
import json,re
from pathlib import Path
from pack_sprites import unpack
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/bowwow'

def main():
    OUT.mkdir(exist_ok=True)
    meta=json.loads((ROOT/'default/hideout/manifest.json').read_text());r=meta['rooms'][3]
    raw=(ROOT/'default/hideout/E2-frames.bin').read_bytes();room=(ROOT/'default/hideout/E2.bin').read_bytes()
    colors=(0,5,7,12);bounds=[];data=bytearray()
    assert len(raw)==7*128
    for i in range(7):
        v=unpack(raw[i*128:(i+1)*128]);assert set(v)<=set(colors)
        ink=[(j%16,j//16) for j,c in enumerate(v) if c]
        x=min(x for x,y in ink);y=min(y for x,y in ink)
        bounds.extend((x,y,max(a for a,b in ink)+1-x,max(b for a,b in ink)+1-y))
        p=[colors.index(c) for c in v]
        data.extend(sum(p[j+k]<<(6-k*2) for k in range(4)) for j in range(0,256,4))
    variants=[]
    for n in range(256):
        scene=(ROOT/f'default/combat/R{n:02X}.DAT').read_bytes();palette=scene[11960:12088]
        variant=next((i for i,ink in enumerate((14,13)) if all(palette[p*16+ink]==225 for p in range(8))),2)
        if variant==2:
            assert all(palette[p*16+4]==191 for p in range(8)),hex(n)
            # BG color grouping reserves 4..7 for common actor inks.
            assert all((b>>4)!=4 and (b&15)!=4 for b in scene[:10240]),hex(n)
        variants.append(variant)
    parts=(ROOT/'default/combat/SPRITES.DAT').read_bytes();base=0x6c00+len(parts)
    assert base+len(data)<=0xf000
    (ROOT/'default/combat/BOWWOW.DAT').write_bytes(data)
    h=f'#define BOW_BASE {base}U\n#define BOW_BYTES {len(data)}U\n'
    h+='static const u8 bow_bounds[7][4] PROGMEM={'+','.join('{'+','.join(map(str,bounds[i:i+4]))+'}' for i in range(0,len(bounds),4))+'};\n'
    h+='static const u8 bow_inks[256] PROGMEM={'+','.join(map(str,variants))+'};\n'
    h+='static const u8 bow_expand[3][512] PROGMEM __attribute__((aligned(512)))={\n'
    for blue in (14,13,4):
        p=(0,5,7,blue);values=[v for b in range(256) for v in (p[b>>6]*16+p[(b>>4)&3],p[(b>>2)&3]*16+p[b&3])]
        h+='{'+','.join(map(str,values))+'},\n'
    h+='};\n';(OUT/'assets.h').write_text(h)
    (OUT/'manifest.json').write_text(json.dumps(dict(base=base,bytes=len(data),palette_variants=variants,source_poses=r['source_poses']),indent=2)+'\n')
    print('Following Bow-Wow:',len(data),'SPI bytes;',[(v,variants.count(v)) for v in range(3)])
if __name__=='__main__':main()
