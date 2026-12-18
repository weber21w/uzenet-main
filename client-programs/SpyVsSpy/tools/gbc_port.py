#!/usr/bin/env python3
"""GBC ROM extraction and source-execution evidence for the Mode 14 port.

Reference captures are development inputs, never completed native gameplay.
Only the original ROM supplies banks and reference graphics. No NES data is
used in this pipeline and no writes target the supplied cartridge image.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sys

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'data/gbc'
ROM=ROOT/'resources/Spy vs Spy (USA).gbc'
EXPECTED='21dff6ecc8628075838e84f13977a1cc172e94188868e13ccca5a1e6f193920f'
M14=Path('/home/datastream/dev/uzebox-master/demos/M14Test')
DEPS=Path('/home/datastream/dev/uzebox-master/demos/Shadowgate/default/gbc-deps')


def digest(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def write(p,data):
    p.parent.mkdir(parents=True,exist_ok=True)
    if isinstance(data,str):data=data.encode()
    if not p.exists() or p.read_bytes()!=data:p.write_bytes(data)


def record(p,obj):write(p,json.dumps(obj,indent=2)+'\n')


def source():
    b=ROM.read_bytes()
    assert hashlib.sha256(b).hexdigest()==EXPECTED,'Unexpected GBC source ROM'
    assert len(b)==1048576 and b[0x147:0x14a]==bytes((0x19,5,0))
    check=0
    for v in b[0x134:0x14d]:check=(check-v-1)&255
    assert check==b[0x14d],'Header checksum'
    assert sum(b[:0x14e]+b[0x150:])&65535==int.from_bytes(b[0x14e:0x150],'big'),'Global checksum'
    return b


def extract():
    b=source();banks=[]
    for n in range(64):
        p=OUT/f'source/bank-{n:03d}.bin';write(p,b[n*16384:(n+1)*16384])
        banks.append(dict(bank=n,rom_offset=n*16384,bytes=16384,
            cpu_window=[0,16384] if n==0 else [16384,32768],
            file=str(p.relative_to(ROOT)),sha256=digest(p)))
    entry=b[0x100:0x104]
    meta=dict(rom=str(ROM.relative_to(ROOT)),rom_sha256=EXPECTED,bytes=len(b),
        title=b[0x134:0x13f].decode('ascii'),manufacturer=b[0x13f:0x143].decode('ascii'),
        cgb_flag=b[0x143],cartridge_type=b[0x147],bank_controller='MBC5',external_cartridge_ram_bytes=0,
        entry_bytes=entry.hex(),entry_target=int.from_bytes(entry[2:4],'little') if entry[:2]==b'\0\xc3' else None,
        header_checksum_verified=True,global_checksum_verified=True,banks=banks,
        native_gameplay_implemented=False,asset_formats_classified=False,
        scope='Lossless cartridge-bank extraction; code/data classification and native gameplay remain unfinished.',
        sources={'tools/gbc_port.py':digest(__file__)})
    record(OUT/'manifest.json',meta)
    assert b==b''.join((ROOT/x['file']).read_bytes() for x in banks)
    print('GBC: 64 banks extracted and round-trip verified; immutable ROM checksums pass.')


def sprite_tiles(vram,oam,lcdc):
    """Opaque OBJ footprint after the source first-ten-per-line admission.

    BG/window occlusion is deliberately ignored, giving a conservative tile
    footprint for this source OAM epoch rather than a whole-game maximum.
    """
    touched=set();height=16 if lcdc&4 else 8
    if not lcdc&2:return 0
    for y in range(144):
        active=[i for i in range(40) if oam[i*4]-16<=y<oam[i*4]-16+height][:10]
        for i in active:
            sy,sx,tile,attr=oam[i*4:i*4+4];sx-=8;sy-=16
            row=y-sy
            if attr&64:row=height-1-row
            if height==16:tile&=254
            bank=1 if attr&8 else 0
            off=tile*16+row*2;lo,hi=vram[bank][off:off+2]
            for dx in range(8):
                x=sx+dx
                if not 0<=x<160:continue
                bit=dx if attr&32 else 7-dx
                if (lo|hi)&(1<<bit):touched.add((y//8)*20+x//8)
    return len(touched)


def palettes_for_image(rgb):
    """Try exact per-cell palettes using the Mode14 8 x 16 lookup shape.

    Greedy packing success is a constructive fit; failure is not an
    impossibility proof. Source RGB identities are retained during packing.
    """
    sets=[]
    for ty in range(18):
        for tx in range(20):
            sets.append(frozenset(tuple(rgb[(y*160+x)*3:(y*160+x)*3+3])
                for y in range(ty*8,ty*8+8) for x in range(tx*8,tx*8+8)))
    groups=[]
    for colors in sorted(set(sets),key=lambda s:(-len(s),sorted(s))):
        if len(colors)>16:return dict(fits=False,reason='Cell exceeds 16 source colors',maximum_cell_colors=len(colors))
        options=[(len(g|colors),i) for i,g in enumerate(groups) if len(g|colors)<=16]
        if options:
            _,i=min(options);groups[i]|=colors
        else:groups.append(set(colors))
    return dict(fits=len(groups)<=8,palette_groups=len(groups),maximum_cell_colors=max(map(len,sets)),
        palette_sizes=list(map(len,groups)),source_rgb_palettes=[sorted(g) for g in groups],
        method='Constructive greedy packing of unchanged source RGB identities',
        scope='Static captured image representation only; runtime palette changes and timing are unqualified.')


def mode14_frame(rgb,fit):
    """Compile an opaque reference frame; this is not an OBJ sprite format."""
    assert fit['fits']
    pals=fit['source_rgb_palettes'];attrs=bytearray();indices=bytearray(160*144)
    for ty in range(18):
        for tx in range(20):
            cells=[(y*160+x) for y in range(ty*8,ty*8+8) for x in range(tx*8,tx*8+8)]
            colors={tuple(rgb[q*3:q*3+3]) for q in cells}
            pal=next(i for i,p in enumerate(pals) if colors<=set(p));attrs.append(pal)
            for q in cells:indices[q]=pals[pal].index(tuple(rgb[q*3:q*3+3]))
    packed=bytes((a<<4)|b for a,b in zip(indices[::2],indices[1::2]))
    decoded=bytearray()
    for y in range(144):
        for x in range(160):
            q=y*160+x;v=packed[q//2];color=(v&15) if q&1 else v>>4
            decoded.extend(pals[attrs[(y//8)*20+x//8]][color])
    assert bytes(decoded)==rgb,'Mode14 fixture lost source colors or pixels'
    lut=bytearray(128)
    for i,pal in enumerate(pals):
        for j,(r,g,b) in enumerate(pal):
            lut[i*16+j]=((r*7+127)//255)|(((g*7+127)//255)<<3)|(((b*3+127)//255)<<6)
    return packed,bytes(attrs),bytes(lut)


def reference(deps):
    source();extract()
    if deps:sys.path.insert(0,str(deps))
    from pyboy import PyBoy
    import pyboy
    d=OUT/'reference';d.mkdir(parents=True,exist_ok=True)
    local=d/'source.gbc';shutil.copyfile(ROM,local)
    p=PyBoy(str(local),window='null',sound_emulated=False,cgb=True)
    p.set_emulation_speed(0);samples=[];prior=None;peak=0;dirty_peak=0
    def span(bank,start,length):
        # This PyBoy build excludes the final bank address from slice ranges.
        return bytes(p.memory[bank,start:start+length-1]+[p.memory[bank,start+length-1]])
    def capture(name,save=True):
        nonlocal prior,peak,dirty_peak
        rgb=p.screen.image.convert('RGB').tobytes()
        vram=[span(i,0x8000,8192) for i in (0,1)]
        oam=bytes(p.memory[0xfe00:0xfea0]);lcdc=p.memory[0xff40]
        obj=sprite_tiles(vram,oam,lcdc);peak=max(peak,obj)
        changed=0
        if prior is not None:
            changed=sum(any(rgb[(y*160+x)*3:(y*160+x)*3+3]!=prior[(y*160+x)*3:(y*160+x)*3+3]
                for y in range(ty*8,ty*8+8) for x in range(tx*8,tx*8+8))
                for ty in range(18) for tx in range(20))
            dirty_peak=max(dirty_peak,changed)
        prior=rgb
        row=dict(name=name,frame=p.frame_count,pc=p.register_file.PC,lcdc=lcdc,
            scy=p.memory[0xff42],scx=p.memory[0xff43],wy=p.memory[0xff4a],wx=p.memory[0xff4b],
            opaque_obj_tile_footprint=obj,changed_display_cells=changed,rgb_sha256=hashlib.sha256(rgb).hexdigest())
        if save:
            row['mode14_palette_fit']=palettes_for_image(rgb)
            if row['mode14_palette_fit']['fits']:
                frame,attrs,lut=mode14_frame(rgb,row['mode14_palette_fit'])
                row['mode14_exact_rgb_round_trip_pixels']=160*144
            palettes=[]
            for index,data in ((0xff68,0xff69),(0xff6a,0xff6b)):
                old=p.memory[index];values=[]
                for i in range(64):p.memory[index]=i;values.append(p.memory[data])
                p.memory[index]=old
                palettes.append(bytes(values))
            files={f'{name}.rgb':rgb,f'{name}.vram0':vram[0],f'{name}.vram1':vram[1],f'{name}.oam':oam,
                f'{name}.bgpal':palettes[0],f'{name}.objpal':palettes[1],
                f'{name}.io':bytes(p.memory[0xff00:0xff80]),f'{name}.hram':bytes(p.memory[0xff80:0x10000]),
                f'{name}.wram':span(0,0xc000,4096)+b''.join(span(b,0xd000,4096) for b in range(1,8))}
            if row['mode14_palette_fit']['fits']:
                files.update({f'{name}.m14-frame.bin':frame,f'{name}.m14-attributes.bin':attrs,
                    f'{name}.m14-palette.bin':lut})
            for n,b in files.items():write(d/n,b)
            p.screen.image.save(d/f'{name}.png')
            with (d/f'{name}.state').open('wb') as f:p.save_state(f)
            row['outputs']={n:digest(d/n) for n in files}
        samples.append(row)
    try:
        # Unmodified boot -> intro -> title -> built-in demonstration. This
        # is an observation route, not user TAS or native gameplay validation.
        for frame,name in ((240,'publisher'),(1200,'intro'),(1800,'title'),(3600,'demo-start')):
            p.tick(frame-p.frame_count,True,False);capture(name)
        prior=None;dirty_peak=0
        for i in range(256):
            p.tick(1,True,False);capture(f'demo-{i:03d}',i in (0,127,255))
    finally:p.stop(save=False)
    assert digest(ROM)==EXPECTED
    assert len({r['rgb_sha256'] for r in samples[-256:]})>1,'Observation window did not contain moving frames'
    result=dict(passed=True,rom_sha256=EXPECTED,reference_module=str(pyboy.__file__),
        reference_module_sha256=digest(pyboy.__file__),sources={'tools/gbc_port.py':digest(__file__)},
        route='Unmodified CGB boot, idle to frame 3600, then 256 consecutive built-in demonstration frames; no buttons or RAM writes. Palette-index registers are restored after capture reads.',
        width=160,height=144,measured_demo_frames=256,maximum_observed_obj_tiles=peak,
        maximum_consecutive_demo_changed_cells=dirty_peak,samples=samples,
        native_runtime_qualified=False,tas_qualified=False,complete_game_bound=False)
    record(d/'report.json',result)
    print('GBC reference: 256 demo frames; peak opaque OBJ footprint',peak,'tiles; peak consecutive changed cells',dirty_peak)


def engine(path):
    path=path.resolve()
    files=['videoMode14/videoMode14core.s','videoMode14/videoMode14_spi.s',
        'videoMode14/videoMode14_4bpp.s','videoMode14/videoMode14.def.h',
        'videoMode14/videoMode14.c','tiles.s','cache.h','sprites.c']
    refs={str(path/n):digest(path/n) for n in files}
    result=dict(engine=str(path),sources=refs,width=160,source_height=144,packed_framebuffer_bytes=160*144//2,
        local_palette_lookup_bytes=128,cell_attributes_bytes=20*18,
        existing_scratch_capacity=53,scratch_bytes_per_slot=34,
        intended_runtime='Native AVR assembly; ASM scanout/span/flush primitives are candidates for reuse.',
        excluded=['LADX-specific game logic','Executable chainloading or runtime flash rewrites'],
        adaptations_needed=['Translate required C orchestration to AVR assembly',
            'Bind extracted GBC graphics and palette identities to native rendering',
            'Measure source-equivalent gameplay at 60 Hz with scanout enabled',
            'Retain only one padded UZE using packrom dependency payload'],
        native_runtime_qualified=False)
    record(OUT/'mode14-engine.json',result)
    print('Mode14 reference pinned; native Spy GBC runtime is not implemented yet.')


def verify():
    source();m=json.loads((OUT/'manifest.json').read_text())
    for b in m['banks']:assert digest(ROOT/b['file'])==b['sha256']
    assert b''.join((ROOT/b['file']).read_bytes() for b in m['banks'])==ROM.read_bytes()
    e=json.loads((OUT/'mode14-engine.json').read_text())
    for n,h in e['sources'].items():assert digest(n)==h,('Changed Mode14 reference',n)
    print('GBC bank round-trip and Mode14 source bindings: PASS')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=('extract','reference','engine','verify'))
    p.add_argument('--deps',type=Path,default=DEPS);p.add_argument('--engine',type=Path,default=M14)
    a=p.parse_args()
    if a.action=='extract':extract()
    elif a.action=='reference':reference(a.deps)
    elif a.action=='engine':engine(a.engine)
    else:verify()
