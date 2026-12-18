#!/usr/bin/env python3
"""Verify normalized shared art, SD packing and actual C AI driving on all tracks."""
from pathlib import Path
import re,json,subprocess,shutil,tempfile,hashlib
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def need(ok,message):
    if not ok: raise SystemExit('FAIL '+message)
    print('PASS '+message,flush=True)
h=(ROOT/'assets/track_catalog.h').read_text()
num=lambda name:int(re.search(name+r'\s+(0x[0-9a-f]+|\d+)',h)[1],0)
count,stride=num('RCP_TRACK_COUNT'),num('RCP_TRACK_STRIDE')
data=(ROOT/'assets/track_catalog.bin').read_bytes()
report=json.loads((ROOT/'assets/track_catalog.json').read_text())
need([r['source'] for r in report['tracks']]==[f'track_source{i}.png' for i in range(1,8)],'tracks 1–7 are installed in numeric order')
need(len(data)==num('RCP_TRACK_VARIANTS')*stride and sum(data)&65535==num('RCP_TRACK_SUM16'),'sector-aligned catalog matches loader checksum')
need(num('RCP_TRACK_SPI')+len(data)<=4*1024*1024,'catalog fits the 4 MiB SPI module')
s=(ROOT/'assets/track_assets.c').read_text().split('rcproam_track_tiles',1)[1].split('{',1)[1].split('#include',1)[0]
raw=bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',s)); tiles=[raw[i:i+64] for i in range(0,len(raw),64)]
for index,track in enumerate(report['tracks']):
    slot=data[index*stride:(index+1)*stride]; m=slot[:16384]
    need(hashlib.sha256((ROOT/'assets'/track['source']).read_bytes()).hexdigest()==track['source_sha256'],f"track {track['track']} catalog matches the current source revision")
    need(max(m)<195,'normalized map references only the existing flash bank')
    im=Image.open(ROOT/'assets'/track['normalized']).convert('RGB'); pixels=im.load(); exact=True
    for ty in range(128):
        for tx in range(128):
            t=tiles[m[ty*128+tx]]
            for y in range(8):
                for x in range(8):
                    r,g,b=pixels[tx*8+x,ty*8+y]
                    exact &= t[y*8+x]==((round(b*3/255)<<6)|(round(g*7/255)<<3)|round(r*7/255))
    need(exact,f"{track['source']} normalized artwork matches the unchanged 195 flash tiles")
    quad=slot[num('RCP_TRACK_QUAD_OFFSET'):num('RCP_TRACK_QUAD_OFFSET')+65536]
    need(all(quad[(ty*128+tx)*4+k]==m[min(ty+k,127)*128+tx] for ty in range(128) for tx in range(128) for k in range(4)),f"track {track['track']} physics window matches its map")
    meta=slot[num('RCP_TRACK_META_OFFSET'):num('RCP_TRACK_META_OFFSET')+24]
    grid=b''.join(x.to_bytes(2,'little')+y.to_bytes(2,'little')+bytes((track['heading'],)) for x,y in track['grid'])
    need(meta[:20]==grid and meta[20:24]==bytes((*track['preview'],track['track']//10,track['track']%10)),f"track {track['track']} preview and grid descriptor match")
need(data[:16384]==(ROOT/'assets/track_map.bin').read_bytes(),'track 1 standalone map matches the selected catalog')
uze=ROOT/'default/RcProAm.uze'
if uze.exists():
    audio=(ROOT/'audio/title.ad4').read_bytes(); gui=(ROOT/'assets/gui_bank.bin').read_bytes()
    packed=uze.read_bytes(); offset=512+60*1024
    need(packed[offset:]==audio+gui+data+(ROOT/'assets/results_bank.bin').read_bytes(),'SD-ready UZE trailer matches the loader order and generated banks')
gcc=shutil.which('gcc'); need(bool(gcc),'host compiler available')
with tempfile.TemporaryDirectory() as temp:
    exe=Path(temp)/'tracks.exe'
    subprocess.run([gcc,'-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-sign-compare','-DRCP_TRACK_HOST',
                    '-Itools/nes_equiv/shim','-I.','tools/tracks_host_test.c','rcp_tracks.c',
                    'rcp_ai.c','car_physics.c','rcp_contact.c','assets/track_surface.c','-o',str(exe)],cwd=ROOT,check=True)
    subprocess.run([str(exe)],cwd=ROOT,check=True)
