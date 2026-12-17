"""Capture source title and a static stage backdrop, not a gameplay port.

The coarse scanline probe is an extraction aid, not a console accuracy oracle.
Source RAM/VDP snapshots and disassembly are retained for native translation.
"""
from collections import Counter
import hashlib
import json
from pathlib import Path
import sys

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/port'
sys.path.insert(0,str(ROOT/'build/python'))
from sms_reference import SMSNative, sms_color
from PIL import Image

def rgb332(rgb):
    r,g,b=rgb
    return round(r*7/255)|(round(g*7/255)<<3)|(round(b*3/255)<<6)

def dac_rgb(v):
    return ((v&7)*255/7,((v>>3)&7)*255/7,((v>>6)&3)*255/3)

def convert(image,name):
    # Preserve all 192 SMS rows at exactly half size. Eight border rows above
    # and below make the full 128x112 scanout; no source HUD rows are cropped.
    image=image.resize((128,96),Image.Resampling.NEAREST)
    im=Image.new('RGB',(128,112));im.paste(image,(0,8))
    colors=[rgb332(p) for p in im.getdata()]
    palette=[0,255,63]
    for color,count in Counter(colors).most_common():
        if color not in palette:palette.append(color)
        if len(palette)==16:break
    palette += [0]*(16-len(palette))
    def distance(a,b):return sum((x-y)**2 for x,y in zip(dac_rgb(a),dac_rgb(b)))
    mapping={c:min(range(16),key=lambda i:distance(c,palette[i])) for c in set(colors)}
    indices=[mapping[c] for c in colors]
    packed=bytes((indices[i]<<4)|indices[i+1] for i in range(0,len(indices),2))
    preview=Image.new('RGB',(128,112))
    preview.putdata([tuple(round(c) for c in dac_rgb(palette[i])) for i in indices])
    preview.save(OUT/f'{name}-128.png')
    return packed,bytes(palette)

def extract():
    OUT.mkdir(parents=True,exist_ok=True)
    rom=(ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes()
    digest=hashlib.sha256(rom).hexdigest()
    probe=SMSNative(rom)
    snapshots={}
    for f in range(700):
        pressed=(40<=f<44 or 100<=f<104 or 180<=f<184 or 300<=f<304 or
                 (f>360 and f%30<2))
        probe.joy=0xef if pressed else 0xff
        probe.run_frame()
        if probe.frame in (90,690,700):
            name={90:'title',690:'stage',700:'stage-next'}[probe.frame]
            # The stage snapshot is deliberately a background-only capture.
            saved=bytes(probe.vram)
            sat=(probe.vreg[5]&126)<<7
            probe.vram[sat]=208
            image=probe.render()
            probe.vram[:]=saved
            image.save(OUT/f'{name}-source.png')
            for suffix,data in [('ram',probe.ram),('vram',probe.vram),('cram',probe.cram)]:
                (OUT/f'{name}.{suffix}').write_bytes(data)
            snapshots[name]={'frame':probe.frame,'pc':probe.cpu.pc,'banks':probe.bank[:],
                             'vreg':list(probe.vreg),'image':image}
    title,tp=convert(snapshots['title']['image'],'title')
    stage,sp=convert(snapshots['stage']['image'],'stage')
    payload=title+stage+tp+sp
    payload+=bytes((-len(payload))%512)
    (OUT/'WOLF.DAT').write_bytes(payload)
    (OUT/'assets.h').write_text('#pragma once\n#define OW_ASSET_BYTES '+str(len(payload))+'UL\n'
        '#define OW_SCENE_BYTES 7168u\n#define OW_PALETTE_OFFSET 14336u\n')
    import z80
    dis=[]
    for bank in range(2):
        a=bank*0x4000
        while a<(bank+1)*0x4000:
            text,n=z80.Z80Machine._disasm(rom[a:a+4]);n=max(1,n)
            dis.append(f'{a:05x}: {rom[a:a+n].hex():10} {text}')
            a+=n
    (OUT/'banks-0-1.disasm').write_text('\n'.join(dis)+'\n')
    report={'rom':{'file':'assets/Operation Wolf (U) [!].sms','bytes':len(rom),'sha256':digest},
            'status':'Original artwork snapshots for offline extraction; no runtime playback',
            'source_coordinates':[256,192],'logical_display':[128,112],
            'scaling':'nearest 2:1 with eight black rows above and below',
            'palette':'16 DAC colors per scene, lossy nearest RGB conversion',
            'payload_bytes':len(payload),'scenes':{k:{a:b for a,b in v.items() if a!='image'} for k,v in snapshots.items()},
            'probe_limitations':'Coarse scanline Z80/VDP aid, not pixel/cycle accurate SMS hardware',
            'source_routines':{'aim':'bank 0 $1279-$1359','shoot':'bank 0 $135a-$144f',
                               'ammo_score':'bank 0 $1471-$148c','light_phaser':'bank 0 $148d-$15bf'}}
    (OUT/'assets.json').write_text(json.dumps(report,indent=2)+'\n')
    return report

if __name__=='__main__': print(json.dumps(extract(),indent=2))
