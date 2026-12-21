"""Extract original 160A title colours; PackBits keeps the logo compact."""
from pathlib import Path
import re
from rip_7800_gfx import write_indexed_png
ROOT=Path(__file__).resolve().parents[1]
def table(asm,label):
    source=asm.split('\n'+label+'\n',1)[1];out=[]
    for line in source.splitlines():
        line=line.split(';')[0].strip()
        if not line:continue
        if not line.startswith('.byte'):break
        for token in line[5:].split(','):
            match=re.fullmatch(r'([<>]?)\$([0-9A-Fa-f]+)',token.strip())
            if not match:raise ValueError(token)
            value=int(match[2],16)
            out.append(value>>8 if match[1]=='>' else value&255 if match[1]=='<' else value)
    return out

def extract():
    asm=(ROOT/'assets/disassembly.txt').read_text();rom=(ROOT/'assets/Joust (USA).bin').read_bytes()
    t=lambda label:table(asm,label)
    dll=t('DllLUT');zones=[dll[i+1]*256+dll[i+2] for i in range(0,len(dll),3)][2:-3]
    zone=lambda dest:max(i for i,p in enumerate(zones) if p<=dest and dest-p<90)
    data=lambda address:rom[address-0x8000]
    image=[[0]*160 for _ in range(192)]
    def draw(dest,x,width,get):
        y=zone(dest)*8
        for row in range(8):
            for n in range(width):
                value=get(row,n)
                for bit in range(4):
                    xx=x+n*4+bit;color=(value>>(6-bit*2))&3
                    if xx<160 and color:image[y+row][xx]=color if color<3 else 0
    lo=t('TitleScrDLAddrLoLUT');hi=t('TitleScrDLAddrHiLUT')
    pl=t('TitleScrCharObject_LoAddress');ph=t('TitleScrCharObject_HiAddress')
    widths=t('TitleScrCharObject_PalleteWidth');xs=t('TitleScrCharObject_XCoordinate');chars=t('MiddleTitleLogoDataCharsLUT')
    for i in range(53,81):
        ptr=ph[i]*256+pl[i]-0x2260
        draw(hi[i]*256+lo[i],xs[i],32-(widths[i]&31),lambda row,n:data((0xcf-row)*256+chars[ptr+n]))
    dl=t('TitleScrCharacterObjectLoLUT');dh=t('TitleScrCharacterObjectHiLUT')
    gl=t('TitleScrSpriteObjectLoLUT');gh=t('TitleScrSpriteObjectHiLUT')
    widths=t('TitleScrSpriteObject_PaletteWidth');xs=t('TitleScrSpriteObject_XCoordinate')
    for i in range(10):
        draw(dh[i]*256+dl[i],xs[i],32-(widths[i]&31),lambda row,n:data((gh[i]+7-row)*256+gl[i]+n))
    return image

def emit():
    image=extract()
    small=[[image[32+y*80//32][11+x*138//96] for x in range(96)] for y in range(32)]
    unique=[];mapping=[]
    for y in range(0,32,8):
        for x in range(0,96,8):
            tile=tuple(sum(small[y+r][x+b+p]<<(6-p*2) for p in range(4)) for r in range(8) for b in (0,4))
            if not any(tile):mapping.append(255);continue
            if tile not in unique:unique.append(tile)
            mapping.append(unique.index(tile))
    assert len(unique)<=47
    raw=[b for tile in unique for b in tile];packed=[];i=0
    while i<len(raw):
        run=1
        while i+run<len(raw) and raw[i+run]==raw[i] and run<128:run+=1
        if run>=3:packed.extend((127+run,raw[i]));i+=run
        else:
            start=i;i+=run
            while i<len(raw) and i-start<128:
                run=1
                while i+run<len(raw) and raw[i+run]==raw[i] and run<128:run+=1
                if run>=3:break
                i+=min(run,128-(i-start))
            packed.extend((i-start-1,*raw[start:i]))
    from mode13_palette import pack_extended_pair,MODE13_PALETTE_RGB888
    colors=(0,11,3,0)
    pairs=[pack_extended_pair(colors[v>>2],colors[v&3]) for v in range(16)]
    header='/* ROM-derived 160A title; regenerate with tools/emit_joust_title.py. */\n'
    header+=f'#define TITLE_TILE_COUNT {len(unique)}u\n'
    header+='static const u8 TitleBits[] __attribute__((section(".joust_title_rom"),used)) = {'+','.join(map(str,packed[:376]))+'};\n'
    header+='static const u8 TitleMore[] PROGMEM = {'+','.join(map(str,packed[376:]))+'};\n'
    header+='static const u8 TitlePairs[] PROGMEM = {'+','.join(map(str,pairs))+'};\n'
    header+='static const u8 TitleMap[] PROGMEM = {'+','.join(map(str,mapping))+'};\n'
    from joust_rom_graphics import NTSC
    asm=(ROOT/'assets/disassembly.txt').read_text()
    # The title border has its own changing DAC colour, independent of game inks.
    def dac(code):
        rgb=NTSC[code]
        return min(range(256),key=lambda v:sum((a-b)**2 for a,b in zip(rgb,((v&7)*255/7,((v>>3)&7)*255/7,((v>>6)&3)*85))))
    header+='static const u8 TitleBorderColors[] PROGMEM = {'+','.join(str(dac(c)) for c in table(asm,'TitleColors'))+'};\n'
    header+='static const u8 TitleBorderBits[] PROGMEM = {'+','.join(str(sum((4<=((x+y)&7)<=5)<<(7-x) for x in range(8))) for y in range(8))+'};\n'
    assert mapping==[255,255,*range(10),255,*range(10,45)],'Update native sequential title placement'
    (ROOT/'generated/joust_title.h').write_text(header)
    write_indexed_png(ROOT/'generated/joust_title.png',small,[MODE13_PALETTE_RGB888[i] for i in colors[:3]])
if __name__=='__main__':emit()
