#!/usr/bin/env python3
"""Actual menu renderer, online protocol, lossless asset compaction and budgets."""
from pathlib import Path
import re, shutil, subprocess, tempfile, struct
ROOT=Path(__file__).resolve().parents[1]
def need(ok,message):
    if not ok: raise SystemExit('FAIL '+message)
    print('PASS '+message)
gcc=shutil.which('gcc'); need(gcc is not None,'host compiler available')
with tempfile.TemporaryDirectory(prefix='rcp_frontend_') as d:
    td=Path(d)
    for test,src in [('frontend','rcp_frontend.c')]:
        exe=td/(test+'.exe')
        subprocess.run([gcc,'-O2','-std=c99','-Wall','-Wextra','-Werror',
                        '-Itools/nes_equiv/shim','-I.',f'tools/{test}_host_test.c',src,*(['rcp_series.c'] if test=='frontend' else []),'-o',str(exe)],cwd=ROOT,check=True)
        subprocess.run([str(exe),d],cwd=ROOT,check=True)
    preview=(td/'preview.bin').read_bytes()
    catalog=(ROOT/'assets/track_catalog.bin').read_bytes()
    need(preview[:800]==catalog[0x5000:0x5320] and preview[800:2848]==catalog[0x4800:0x5000],'preview uses the complete pre-generated track overview')
    try:
        from PIL import Image
        tiles=[]
        for source in ['assets/track_assets.c','assets/banner_tiles.inc']:
            text=(ROOT/source).read_text()
            if source.endswith('.c'): text=text.split('rcproam_track_tiles',1)[1].split('};',1)[0]
            tiles+=list(int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',text))
        banner_count=int(re.search(r'RCP_BANNER_TILE_COUNT (\d+)u',(ROOT/'assets/banner_tiles.h').read_text())[1])
        need(len(tiles)==(195+banner_count)*64,'preview uses the shipped flash track and countdown tiles')
        canvas=Image.new('RGB',(224*3*3,192*3))
        for screen,name in enumerate(['title','setup','preview']):
            data=(td/(name+'.bin')).read_bytes()
            cells=dict((struct.unpack_from('<H',data,3105+2*i)[0],i) for i in range(data[3104]))
            img=Image.new('RGB',(224,192))
            for y in range(192):
                for x in range(224):
                    cell=(y//8)*256+x//8; offset=(y%8)*8+x%8
                    id=data[(y//8)*32+x//8]
                    if True: code=data[800+(id-128)*64+offset] if id>=128 else [0,255,3,16,128,146][id]
                    else: code=data[800+cells[cell]*64+offset] if cell in cells else tiles[id*64+offset]
                    img.putpixel((x,y),((code&7)*255//7,((code>>3)&7)*255//7,(code>>6)*255//3))
            canvas.paste(img.resize((672,576),getattr(Image,'Resampling',Image).NEAREST),(screen*672,0))
        canvas.save(ROOT/'assets/frontend_preview.png')
    except ImportError: print('SKIP preview PNG: Pillow unavailable')

header=(ROOT/'assets/banner_tiles.h').read_text().split('PROGMEM={',1)[1]
header=re.sub(r'/\*.*?\*/','',header,flags=re.S)
original=list(map(int,re.findall(r'\b\d+\b',header)))[:588]
# Pass237: the band-map rows are stored in the SPI GUI bank (no RLE in flash)
gh=(ROOT/'assets/gui_bank.h').read_text()
lay=int(re.search(r'RCP_GUI_LAYOUT_SPI (0x[0-9a-f]+)UL',gh).group(1),16)-int(re.search(r'RCP_GUI_SPI\s+(0x[0-9a-f]+)UL',gh).group(1),16)
decoded=list((ROOT/'assets/gui_bank.bin').read_bytes()[lay:lay+588])
need(decoded==original,'GUI-bank banner rows match every tile of READY/SET/GO')
ori=(ROOT/'assets/car_orientations.h').read_text().split('PROGMEM = {',1)[1].split('};',1)[0]
ori=re.sub(r'/\*.*?\*/','',ori,flags=re.S)
values=list(map(int,re.findall(r'\b\d+\b',ori)))
need(all(min(values[i*4:i*4+4])//4==(i&31 if (i&31)<=16 else 32-(i&31)) for i in range(64)),
     'arithmetic source frame matches all 64 original steering orientations')
flags=(ROOT/'assets/car_orientations.h').read_text().split('car_orientation_flags',1)[1].split('{',1)[1].split('};',1)[0]
flags=re.sub(r'/\*.*?\*/','',flags,flags=re.S).replace('M18_SPRITE_FLIP_X','1').replace('M18_SPRITE_FLIP_Y','2')
flags=[eval(v.strip(),{'__builtins__':{}},{}) for v in flags.split(',') if v.strip()]
need(flags==[(1 if i>32 else 0)|(2 if 16<i<=48 else 0) for i in range(64)],
     'arithmetic flip flags preserve every original steering orientation')
maptext=(ROOT/'default/RcProAm.map').read_text()
end=int(re.search(r'0x([0-9a-f]+)\s+(?:PROVIDE \()?__bss_end\b',maptext).group(1),16)-0x800000
need(0x1100-end>=220,f'linked SRAM leaves {0x1100-end} stack bytes')
data=re.search(r'^\.data\s+0x[0-9a-f]+\s+0x([0-9a-f]+) load address 0x([0-9a-f]+)',maptext,re.M)
flash=int(data[1],16)+int(data[2],16)
need(flash<=61440,f'application flash {flash}/61440 bytes')
