#!/usr/bin/env python3
"""Native streamed-frame composition from original OAM, CHR and PPU state.

All expected pictures are decoded independently with NES ownership/first-eight
semantics. No host-precomposed sprite tile or palette is supplied to the AVR.
This is composition/scanout preparation evidence, not gameplay timing.
"""
import argparse
from hashlib import sha256
import json
from PIL import Image
from pathlib import Path
from audit_reference import picture
from check_compositor import synthetic as legacy_scene
from check_fat import write_memory
from check_stream_video import build
from emulator import Emulator
from nes_colors import NES_REFERENCE_RGB
from title_assets import dac
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed


def decoded_native(emu,symbols):
    ram=emu.memory('SRAM',0x100,1792)
    palette=emu.memory('SRAM',0x800,1281)
    meta=emu.memory('SRAM',symbols['spy_stream_cells']&4095,720)
    cells=[(int.from_bytes(meta[i//4*3:i//4*3+3],'little')>>((i%4)*6))&63 for i in range(960)]
    stream=emu.memory('SPIRAM',0x16000,15600)
    out=bytearray()
    for y in range(240):
        for x in range(256):
            cell=cells[y//8*32+x//8]
            if cell<55:
                token=ram[cell*32+y%8*4+x%8//2]
                out.append(palette[1024+token+(x&1)])
            else:
                assert 56<=cell<60,('Unexpected active cell',cell)
                token=stream[y*65+x//4]
                if x&2:token=(token>>4)|(token<<4&255)
                out.append(palette[(cell-56)*256+token+(x&1)])
    return bytes(out),ram,meta


def cases(rom,reference):
    rows=[];hashes={}
    if reference:
        path=Path(reference).resolve();m=json.loads((path/'report.json').read_text());assert m['rom_sha256']==rom.digest
        for name in sorted({Path(p).stem for p in m['captures']}):
            data=[]
            for ext in ('cpu','ppu'):
                p=name+'.'+ext;v=(path/p).read_bytes();assert sha256(v).hexdigest()==m['captures'][p]
                hashes[p]=m['captures'][p];data.append(v)
            png=name+'.png';image=Image.open(path/png).convert('RGB')
            assert sha256((path/png).read_bytes()).hexdigest()==m['captures'][png]
            expected_rgb=bytes(channel for color in picture(chr_pixels(rom.chr),*data)[1][8*256:232*256] for channel in NES_REFERENCE_RGB[color])
            assert image.size==(256,224) and image.tobytes()==expected_rgb,('Original RGB calibration',name)
            hashes[png]=m['captures'][png]
            rows.append(('original-'+name,*data,0))
    for name in ('priority-flips-clipping','left-clipped','disabled','overflow'):
        cpu,ppu=legacy_scene(rom,name)
        rows.append((name,cpu,ppu,1 if name=='overflow' else 0))
    # Each original CHR bank supplies a four-value tile; four aligned sprites
    # cover four BG palettes. This produces sixteen required cache colors,
    # then a distinct case exceeds sixteen and must reject without reduction.
    tiles=chr_pixels(rom.chr)
    bg=next(i for i,t in enumerate(tiles[256:]) if len(set(t))==4)
    sp=next(i for i,t in enumerate(tiles[:256]) if len(set(t))==4)
    for exhausted in (False,True):
        cpu=bytearray(65536);cpu[0]=0x90;cpu[1]=30
        for i in range(0x200,0x300,4):cpu[i]=240
        for i,(x,y) in enumerate(((16,16),(32,16),(16,32),(32,32))):cpu[0x200+i*4:0x204+i*4]=bytes([y-1,sp,i if exhausted else 0,x])
        ppu=bytearray(16384);ppu[0x2000:0x23c0]=bytes([bg])*960;ppu[0x23c0:0x2400]=bytes([0xe4])*64
        codes=[15];seen={dac(NES_REFERENCE_RGB[15])}
        for c,rgb in enumerate(NES_REFERENCE_RGB):
            value=dac(rgb)
            if value not in seen: codes.append(c);seen.add(value)
        assert len(codes)>=25
        ppu[0x3f00:0x3f10]=bytes(v for p in range(4) for v in (15,*codes[1+p*3:4+p*3]))
        ppu[0x3f10:0x3f20]=bytes(v for p in range(4) for v in (15,*codes[13+p*3:16+p*3]))
        rows.append(('colors-exhausted' if exhausted else 'all-sixteen-colors',bytes(cpu),bytes(ppu),2 if exhausted else 0))
    cpu,ppu=rows[-2][1:3]
    bad=bytearray(cpu);bad[0]|=32;rows.append(('8x16-rejected',bytes(bad),ppu,3))
    rows.append(('stale-map-rejected',cpu,ppu,4))
    return rows,hashes


def main(args):
    rom=Rom.read(source_rom());rows,capture_hashes=cases(rom,args.reference)
    if args.limit:rows=rows[:args.limit]
    directory=ROOT/'data/tests/stream-sprites';directory.mkdir(parents=True,exist_ok=True)
    files=('src/stream_sprites.S','src/stream_cells.S','src/stream_background.S','src/stream_config.h','videoModeSpyStream/scanout.S',
           'tests/stream_fixture.S','tools/check_stream_sprites.py','tools/check_stream_video.py','tools/nes_colors.py',
           'data/stream/foreground-pair-encode.bin','data/stream/foreground-pair-indices.bin','data/stream/nes-dac.bin')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in files}
    elf,symbols=build(args,directory);reports=[];payload=(ROOT/'data/SpyVsSpy.dat').read_bytes()
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def put(address,data):
            while data:
                count=min(len(data),4096-(address&4095));write_memory(emu,'SRAM',address&4095,data[:count]);address+=count;data=data[count:]
        emu.command(f"RUN_TO {symbols['stream_ready']//2}");emu.wait()
        write_memory(emu,'SPIRAM',0,payload)
        guards=[]
        for start,end in ((len(payload),0x10000),(0x10800,0x15000),(0x15824,0x16000),(0x19cf0,0x1a000),(0x1a1b8,0x20000)):
            data=bytes((i*31+(i>>7)*19)&255 for i in range(start,end));write_memory(emu,'SPIRAM',start,data);guards.append((start,data))
        put(symbols['stream_build_enable']&65535,b'\4')
        stack_start=symbols['__bss_end']&65535
        stack_guard=bytes([0xa7])*(0x10e0-stack_start)
        put(stack_start,stack_guard)
        row_start=symbols['spy_stream_rows']&65535
        row_guard=bytes((i*43+17)&255 for i in range(66))

        for index,(name,cpu,ppu,status) in enumerate(rows):
            if index:emu.command(f"RUN_TO {symbols['stream_ready']//2}");emu.wait()
            video=ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([cpu[1],0,0,0])
            write_memory(emu,'SPIRAM',0x10000,cpu[:2048]);write_memory(emu,'SPIRAM',0x15000,video)
            put(symbols['stream_build_control']&65535,cpu[:2])
            emu.command(f"RUN_TO {symbols['spy_stream_sprites']//2}");emu.wait()
            original_stream=emu.memory('SPIRAM',0x16000,15600)
            if status==4:put(symbols['spy_stream_cells']&65535,b'\0')
            put(row_start,row_guard)
            old=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();new=emu.command('READ_REGS')
            assert new['regs'][24]==status,(name,'native status',new['regs'][24],status)
            assert new['regs'][1]==0
            actual_rows=emu.memory('SRAM',row_start&4095,min(66,4096-(row_start&4095)))
            if len(actual_rows)<66:actual_rows+=emu.memory('SRAM',0,66-len(actual_rows))
            assert actual_rows==row_guard,(name,'Decoded row scratch changed')
            for reg in (*range(2,18),28,29):assert old['regs'][reg]==new['regs'][reg],(name,'ABI',reg)
            used=emu.memory('SRAM',symbols['spy_stream_cache_used']&4095,1)[0]
            if status==0:
                expected=bytes(dac(NES_REFERENCE_RGB[c]) for c in picture(chr_pixels(rom.chr),cpu,ppu)[1])
                actual,ram,_=decoded_native(emu,symbols)
                assert actual==expected,(name,'native pixels',[(i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b][:16])
                if name=='all-sixteen-colors':assert len(set(expected))==16,('Fixture must exercise 16 colors',len(set(expected)))
                assert all(ram[1760+i]==ram[1760] for i in range(32))
            assert emu.memory('SPIRAM',0x10000,2048)==cpu[:2048],(name,'authoritative source state')
            assert emu.memory('SPIRAM',0x15000,2084)==video,(name,'source PPU state')
            assert emu.memory('SPIRAM',0x16000,15600)==original_stream,(name,'BG stream changed')
            reports.append({'name':name,'status':status,'cache_tiles':used,'native_avr_cycles':new['cycle']-old['cycle'],
                            'pixels_compared':61440 if status==0 else 0})
            print('PASS: native stream composition',index+1,'/',len(rows),name,'status',status,'cache',used,flush=True)
            emu.command(f"RUN_TO {symbols['stream_built']//2}");emu.wait()
        assert emu.memory('SPIRAM',0,len(payload))==payload
        stack_after=emu.memory('SRAM',stack_start&4095,len(stack_guard))
        margin=next((i for i,(a,b) in enumerate(zip(stack_after,stack_guard)) if a!=b),len(stack_guard))
        assert margin>=16,('Native composition stack margin',margin)
        for start,data in guards:assert emu.memory('SPIRAM',start,len(data))==data,('SPI guard',hex(start))
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in files}
    report={'passed':True,'scope':__doc__,'sources':hashes,'rom_sha256':rom.digest,'elf_sha256':sha256(elf.read_bytes()).hexdigest(),
            'capture_sha256':capture_hashes,'cases':len(reports),'call_saved_abi_checked':True,'source_and_bg_stream_unchanged':True,
            'pixels_compared':sum(v['pixels_compared'] for v in reports),
            'original_rgb_pixels_matched':sum(p.endswith('.png') for p in capture_hashes)*256*224,
            'decoded_row_scratch_preserved':True,'untouched_stack_margin_observed':margin,'results':reports}
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference');p.add_argument('--limit',type=int)
    main(p.parse_args())
