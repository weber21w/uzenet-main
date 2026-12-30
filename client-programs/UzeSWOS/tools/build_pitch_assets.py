#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import argparse

PALETTE = [0x00,0x60,0xA0,0xA4,0x48,0x58,0xD0,0x88,0xD8,0xB6,0x08,0xFF,0x07,0xC0,0xF8,0xEB]
def rgb332(v): return (((v>>6)&3)*85, ((v>>3)&7)*255//7, (v&7)*255//7)
RGB=[rgb332(v) for v in PALETTE]
def nearest(p):
    r,g,b=p[:3];best=0;bd=1<<30
    for i,(pr,pg,pb) in enumerate(RGB):
        d=(r-pr)*(r-pr)+(g-pg)*(g-pg)+(b-pb)*(b-pb)
        if d<bd:best=i;bd=d
    return best

def parse_map(path):
    rows=[]
    for line in path.read_text().splitlines():
        vals=[]
        for t in line.replace(',',' ').split():
            try: vals.append(int(t,0))
            except ValueError: pass
        if vals:rows.append(vals)
    if len(rows)!=55 or any(len(r)!=42 for r in rows):raise SystemExit('expected 55x42 pitch map')
    return rows

def main():
    ap=argparse.ArgumentParser();ap.add_argument('pitch_dir',type=Path);ap.add_argument('--out-c',type=Path,required=True);ap.add_argument('--out-h',type=Path,required=True);ap.add_argument('--preview',type=Path);a=ap.parse_args()
    rows=parse_map(a.pitch_dir/'pitch1.txt');max_id=max(max(r) for r in rows);tiles=[]
    for i in range(max_id+1):
        im=Image.open(a.pitch_dir/f'pt1-{i:04}.png').convert('RGB').resize((6,6),Image.Resampling.BOX)
        idx=[nearest(im.getpixel((x,y))) for y in range(6) for x in range(6)];packed=[]
        for y in range(6):
            row=idx[y*6:(y+1)*6]
            for x in range(0,6,2):packed.append((row[x]<<4)|row[x+1])
        tiles.append(packed)
    a.out_h.write_text('''#ifndef UZESWOS_PITCH_ASSETS_H\n#define UZESWOS_PITCH_ASSETS_H\n#ifdef UZESWOS_HOST\n#include <stdint.h>\ntypedef uint8_t u8;\n#define PROGMEM\n#else\n#include <uzebox.h>\n#include <avr/pgmspace.h>\n#endif\n#define SWOS_PITCH_TILE_COUNT %du\n#define SWOS_PITCH_TILE_BYTES 18u\nextern const u8 swosPitchMap[42u*55u] PROGMEM;\nextern const u8 swosPitchTiles[SWOS_PITCH_TILE_COUNT*SWOS_PITCH_TILE_BYTES] PROGMEM;\n#endif\n''' % len(tiles))
    with a.out_c.open('w') as f:
        f.write('#include "pitch_assets.h"\nconst u8 swosPitchMap[42u*55u] PROGMEM={\n');flat=[v for row in rows for v in row]
        for i in range(0,len(flat),21):f.write('    '+','.join(str(v) for v in flat[i:i+21])+',\n')
        f.write('};\nconst u8 swosPitchTiles[SWOS_PITCH_TILE_COUNT*SWOS_PITCH_TILE_BYTES] PROGMEM={\n');flat2=[v for t in tiles for v in t]
        for i in range(0,len(flat2),18):f.write('    '+','.join(f'0x{v:02x}' for v in flat2[i:i+18])+',\n')
        f.write('};\n')
    if a.preview:
        out=Image.new('RGB',(252,330));pix=out.load()
        for ty,row in enumerate(rows):
            for tx,tid in enumerate(row):
                t=tiles[tid]
                for y in range(6):
                    for x in range(6):
                        b=t[y*3+(x>>1)];idx=(b&15) if x&1 else b>>4;pix[tx*6+x,ty*6+y]=RGB[idx]
        out.save(a.preview)
    print(f'{len(tiles)} tiles, {len(tiles)*18} packed tile bytes')
if __name__=='__main__':main()
