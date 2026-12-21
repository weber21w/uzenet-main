"""Pack mGBA reference captures losslessly in Uzebox DAC space, per 8x8 cell.

Run capture_intro.lua in the supplied mGBA first. Graphics remain SD assets.
Seven arbitrary 16-color cell palettes leave palette 7 for editable menu text.
"""
import json
from pathlib import Path
from PIL import Image, ImageDraw
from export_ladx import dac, rgb_dac, pack4, png_tiles, SRC
import re
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default/combat'
REF=ROOT/'default/reference'
TEXT=[0,255,dac((248,184,152))]+[0]*13

def compile_screen(im):
    cells=[];groups=[]
    for y in range(0,144,8):
        for x in range(0,160,8):
            values=[dac(c) for c in im.crop((x,y,x+8,y+8)).getdata()]
            colors=set(values);assert len(colors)<=16
            cells.append((values,colors))
    for _,colors in sorted(cells,key=lambda c:-len(c[1])):
        if any(colors<=g for g in groups):continue
        candidates=[g for g in groups if len(g|colors)<=16]
        if candidates:min(candidates,key=lambda g:len(colors-g)).update(colors)
        else:groups.append(set(colors))
    assert len(groups)<=7,len(groups)
    pals=[sorted(g)+[0]*(16-len(g)) for g in groups]
    pals += [[0]*16 for _ in range(7-len(pals))]+[TEXT]
    attrs=[];tiles=[]
    for values,colors in cells:
        p=next(i for i,g in enumerate(groups) if colors<=g)
        attrs.append(p);tiles.append(pack4([pals[p].index(c) for c in values]))
    return b''.join(tiles)+bytes(attrs)+bytes(sum(pals,[])),len(groups)

def main():
    OUT.mkdir(exist_ok=True)
    title=Image.open(REF/'title.png').convert('RGB')
    files=Image.open(REF/'files.png').convert('RGB')
    name=Image.open(REF/'name.png').convert('RGB')
    link=files.crop((16,40,32,64))
    colors=TEXT[:3]+sorted({dac(c) for c in link.getdata()}-set(TEXT[:3]))
    assert len(colors)<=16
    TEXT[:]=colors+[0]*(16-len(colors))
    assert title.size==files.size==name.size==(160,144)
    # Strip transient original cursors; the native app draws its own selection.
    files.paste((0,0,0),(16,40,32,64))
    name.paste((0,0,0),(16,56,24,64))
    # DrawSaveSlotName uses CodepointToTileMap; lowercase z is tile 0x3e.
    font=png_tiles('fonts/font.png',sprite=True)
    # Keep the logo/egg, replace the copyright strip with a compact mode box.
    title.paste(title.crop((0,128,160,144)),(0,112))
    draw=ImageDraw.Draw(title)
    draw.rectangle((32,104,135,143),fill=(0,0,0),outline=(255,255,255))
    for row,text in enumerate(('LOCAL','UZELINK','UZENET')):
        for column,ch in enumerate(text):
            tile=font[ord(ch)-65]
            for y in range(8):
                for x in range(8):
                    if tile[y*8+x]:title.putpixel((56+column*8+x,112+row*8+y),(255,255,255))
    glyphs=[pack4([int(c!=0) for c in font[i if i<51 else 0x3e]]) for i in range(52)]
    glyphs.append(bytes(32)) # blank
    cursor=Image.open(REF/'name.png').convert('RGB').crop((16,56,24,64))
    glyphs.append(pack4([2 if max(c)>128 else 0 for c in cursor.getdata()]))
    glyphs.append(pack4([1 if x<=y and x<=7-y else 0 for y in range(8) for x in range(8)]))
    for y in (48,72,96):
        glyphs.append(pack4([int(max(c)>128) for c in files.crop((32,y,40,y+8)).getdata()]))
    for y in range(0,24,8):
        for x in (0,8):glyphs.append(pack4([TEXT.index(dac(c)) for c in link.crop((x,y,x+8,y+8)).getdata()]))
    (OUT/'FONT.DAT').write_bytes(b''.join(glyphs))
    report={}
    for label,im in [('TITLE',title),('FILES',files),('NAME',name)]:
        raw,count=compile_screen(im);(OUT/f'{label}.DAT').write_bytes(raw)
        preview=Image.new('RGB',im.size);preview.putdata([rgb_dac(dac(c)) for c in im.getdata()])
        preview.resize((480,432),Image.Resampling.NEAREST).save(OUT/f'{label.lower()}-asset.png')
        report[label]=dict(bytes=len(raw),palettes=count)
    for src,dst in [('01','TITLE'),('11','MENU')]:
        raw=(ROOT/f'default/music/{src}.GBR').read_bytes();assert len(raw)<32768
        (OUT/f'{dst}.GBR').write_bytes(raw);report[dst+'_music_bytes']=len(raw)
    rows=re.findall(r'db\s+"([^"]+)"',(SRC/'data/name_entry_characters.asm').read_text())
    chars=''.join(row.ljust(16) for row in rows);assert len(chars)==64
    indices=[ord(c)-65 if 'A'<=c<='Z' else ord(c)-97+26 if 'a'<=c<='z' else 52 for c in chars]
    (OUT/'intro.h').write_text('#define INTRO_BYTES 12008U\n#define FONT_BYTES 2048U\nstatic const u8 name_keys[64] PROGMEM={'+','.join(map(str,indices))+'};\n')
    (OUT/'intro-assets.json').write_text(json.dumps(report,indent=2))
    print(report)
if __name__=='__main__':main()
