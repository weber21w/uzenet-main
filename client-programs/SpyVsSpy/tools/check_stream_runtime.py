#!/usr/bin/env python3
"""Run the packaged native title/options/setup path from its single UZE.

Compare $9A00..$9A13 with original execution, then original animation,
projection and OAM producers before checking the native picture and scanout.
This stops at initialized rooms/spies; it does not validate gameplay or the
unfinished source-work/NMI/audio scheduler.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
from PIL import Image
from audit_reference import picture
from check_fat import write_memory
from check_stream_sprites import decoded_native
from check_raster256 import WIDTHS
from emulator import Emulator
from nes_colors import NES_REFERENCE_RGB
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from runtime_reference import call as original_call,flush as original_flush
from title_assets import dac


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom());elf=ROOT/'default/SpyVsSpy.elf';uze=elf.with_suffix('.uze')
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    assert 'spy_runtime_begin_9a00' in symbols and 'spy_fixed_rom_tiles' not in symbols
    directory=ROOT/'data/tests/stream-runtime';directory.mkdir(parents=True,exist_ok=True)
    paths=tuple(str(p.relative_to(ROOT)) for p in sorted((ROOT/'src').glob('*.S')))+(
        'src/native_video_config.h','src/state_access.h','src/source_abi.h','videoModeSpyStream/scanout.S',
        'tools/check_stream_runtime.py','tools/runtime_reference.py','tools/check_stream_sprites.py',
        'tools/nes_colors.py','tools/assets.py','default/Makefile','default/Makefile.raster256')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    matrix=[(0,0)] if not args.matrix else [(m,l) for m in range(3) for l in range(8)]
    reports=[];calls=[];beam_pixels=picture_pixels=0
    for mode,level in matrix:
        name=f'mode{mode}-level{level}'
        with Emulator(args.emulator,uze,directory/name,filename='SpyVsSpy.uze') as emu:
            def address(name):return symbols[name]&4095
            def put(addr,data):
                while data:
                    count=min(len(data),4096-(addr&4095));write_memory(emu,'SRAM',addr&4095,data[:count]);addr+=count;data=data[count:]
            def read(name,n=1):return emu.memory('SRAM',address(name),n)
            def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
            def state():
                value=bytearray(emu.memory('SPIRAM',0x10000,2048))
                value[:256]=emu.memory('SRAM',0xd1c,256)
                hot=emu.memory('SRAM',0xe34,160);value[0x400:0x480],value[0x7a0:0x7c0]=hot[:128],hot[128:]
                return bytes(value)
            def check_call(symbol,operations):
                stop(symbol)
                assert read('render_lines_count')==b'\0',(symbol,'SPI work during scanout')
                before=state();video=emu.memory('SPIRAM',0x15000,2084)
                expected=before;expected_video=video
                pads=read('spy_runtime_pads',2)+b'\0'
                waits=samples=0
                for start,end,argument in operations:
                    expected,expected_video,w,s=original_call(MPU,rom,start,end,expected,expected_video,pads,argument)
                    waits+=w;samples+=s
                old=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();new=emu.command('READ_REGS')
                assert new['regs'][24]==0,(name,symbol,'status',new['regs'][24])
                assert new['regs'][1]==0
                for r in (*range(2,18),28,29):assert old['regs'][r]==new['regs'][r],(symbol,'ABI',r)
                actual=state()
                assert actual[:0x160]+actual[0x200:]==expected[:0x160]+expected[0x200:],(
                    name,symbol,'CPU effects',[(hex(i),a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b and not 0x160<=i<0x200][:16])
                assert emu.memory('SPIRAM',0x15000,2084)==expected_video,(name,symbol,'PPU effects')
                calls.append({'case':name,'function':symbol,'original_video_waits':waits,'original_pad_samples':samples,
                              'elapsed_avr_cycles_including_interrupts':new['cycle']-old['cycle']})
            def expected_picture():
                cpu=bytearray(65536);cpu[:2048]=emu.memory('SPIRAM',0x10000,2048)
                video=emu.memory('SPIRAM',0x15000,2084);ppu=bytearray(16384)
                ppu[0x2000:0x2800],ppu[0x3f00:0x3f20]=video[:2048],video[2048:2080]
                return bytes(dac(NES_REFERENCE_RGB[c]) for c in picture(chr_pixels(rom.chr),cpu,ppu)[1])
            def check_picture(label,beam=False):
                nonlocal beam_pixels,picture_pixels
                expected=expected_picture();actual,_,_=decoded_native(emu,symbols)
                assert actual==expected,(name,label,'native cache pixels',[(i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b][:12])
                if label=='title':assert actual==(ROOT/'data/title/pixels-dac.bin').read_bytes()
                picture_pixels+=61440
                if beam:
                    full=bytearray();previous=None;emu.command('VIDEO_BEAM ENABLE')
                    for y in range(240):
                        emu.command(f'RASTER_BREAK SET {y+9} 1800');emu.wait();v=emu.command('VIDEO_BEAM READ 0 1820')
                        expanded=bytes(c for x,c in enumerate(expected[y*256:(y+1)*256]) for _ in range(WIDTHS[x%8]))
                        row=bytes(v['pixels'][299:1771]);assert row==expanded,(name,label,'beam',y)
                        assert v['pixels'][1771:1800]==[0]*29,(label,'cutoff',y)
                        if previous is not None:assert v['line_start_abs']-previous==1820,(label,'cadence',y)
                        previous=v['line_start_abs'];offset=0
                        for x in range(256):full.append(row[offset+WIDTHS[x%8]//2]);offset+=WIDTHS[x%8]
                    emu.command('RASTER_BREAK CLEAR');beam_pixels+=61440
                    rgb=bytes(c for v in full for c in ((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*255//3))
                    Image.frombytes('RGB',(256,240),rgb).save(directory/(name+'-'+label+'.png'))
            def settled(raw,frames=20,controller=0):
                emu.command(f'SET_INPUT {controller} {raw} 100000')
                # Each input change executes a visible iteration and a held
                # cleanup iteration. Verify both against original instructions.
                for _ in range(2):check_call('spy_options_step_e5b0',[(0xe5b0,0xe5ab,None)])
                emu.frames(frames);emu.command(f'CLEAR_INPUT {controller}')
                for _ in range(2):check_call('spy_options_step_e5b0',[(0xe5b0,0xe5ab,None)])
                emu.frames(frames)
                assert read('spy_runtime_status')==b'\0',(name,'runtime error')
            stop('main');emu.command('SD_RESET')
            stack_start=symbols['__bss_end']&65535
            stack_guard=bytes([0xa7])*(0x10e0-stack_start);put(stack_start,stack_guard)
            flash=emu.memory('FLASH',0,65536)
            emu.frames(200)
            assert read('spy_storage_status')==read('spy_runtime_status')==read('spy_runtime_phase')==b'\0'
            payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();assert emu.memory('SPIRAM',0,len(payload))==payload
            check_picture('title',beam=(mode,level)==(0,0))
            if args.title_only:
                assert emu.memory('FLASH',0,65536)==flash,'Program flash changed'
                assert emu.memory('SPIRAM',0,len(payload))==payload
                reports.append({'mode':mode,'level':level,'title_only':True});break
            emu.command('SET_INPUT 0 8 5');emu.frames(5);assert read('spy_runtime_phase')==b'\1'
            emu.command('CLEAR_INPUT 0')
            check_call('spy_options_prepare_e56e',[(0xe56e,0xe5ab,None)])
            emu.frames(60);assert read('spy_runtime_phase')==b'\3'
            if (mode,level)==(0,0):
                for _ in range(3):settled(4)  # Select cycles all modes and returns.
                settled(128,controller=1)   # Pad2 is sampled but does not select.
            for _ in range(mode):settled(32)
            for _ in range(level):settled(128)
            assert emu.memory('SPIRAM',0x107af,2)==bytes([mode,level]),name
            check_picture('options',beam=(mode,level)==(0,0))
            if (mode,level)==(0,0):
                # Exercise every source attribute value and all four logical NT
                # selectors in the actual executable's metadata-only path.
                # Inject only test inputs at the renderer boundary, then restore
                # them before composition so the real menu remains unchanged.
                def metadata_cells(attrs):
                    cells=[]
                    for y in range(30):
                        for x in range(32):
                            a=attrs[(y//4)*8+x//4]
                            cells.append(56+((a>>((y%4//2)*4+(x%4//2)*2))&3))
                    return sum(v<<(6*i) for i,v in enumerate(cells)).to_bytes(720,'little')
                for index in range(16):
                    raw=256 if index%2==0 else 0
                    emu.command(f'SET_INPUT 0 {raw} 100000')
                    stop('spy_runtime_render')
                    assert read('render_lines_count')==b'\0'
                    assert emu.command('READ_REGS')['regs'][20]==0
                    ctrl=emu.memory('SPIRAM',0x10000,1)
                    control=(ctrl[0]&252)|(index//4)
                    write_memory(emu,'SPIRAM',0x10000,bytes([control]))
                    start=0x153c0+(control&1)*1024
                    saved=emu.memory('SPIRAM',start,64)
                    attrs=bytes(range((index%4)*64,(index%4+1)*64))
                    write_memory(emu,'SPIRAM',start,attrs)
                    before=emu.memory('SPIRAM',0,0x20000)
                    stop('spy_stream_metadata');old=emu.command('READ_REGS')
                    emu.command('STEP_OUT');emu.wait();new=emu.command('READ_REGS')
                    assert new['regs'][24]==new['regs'][1]==0
                    for r in (*range(2,18),28,29):assert old['regs'][r]==new['regs'][r],('metadata ABI',r)
                    assert read('spy_stream_cells',720)==metadata_cells(attrs),('attribute cells',index)
                    assert emu.memory('SPIRAM',0,0x20000)==before,'Metadata changed SPI state'
                    write_memory(emu,'SPIRAM',start,saved)
                    write_memory(emu,'SPIRAM',0x10000,ctrl)
                    # The real menu uses NT0. Restore its metadata before the
                    # following native sprite composition/publication.
                    original=emu.memory('SPIRAM',0x153c0+(ctrl[0]&1)*1024,64)
                    put(symbols['spy_stream_cells']&65535,metadata_cells(original))
                    emu.frames(20)
                emu.command('CLEAR_INPUT 0');emu.frames(40)
                check_picture('options-after-metadata-probes')
            emu.command('SET_INPUT 0 8 100000')
            check_call('spy_runtime_begin_9a00',[(0x9a00,0x9a13,None)])
            check_call('spy_runtime_initial_sprites',[(0x89b9,0x7000,None),(0x9bb4,0x7000,None),
                                                      (0x9b55,0x7000,None),(0x8f37,0x7000,7),(0x8f37,0x7000,2)])
            stop('spy_runtime_flush')
            expected,expected_video,ticks=original_flush(MPU,rom,state(),emu.memory('SPIRAM',0x15000,2084))
            emu.command('STEP_OUT');emu.wait()
            actual=state();assert actual[:0x160]+actual[0x200:]==expected[:0x160]+expected[0x200:],(name,'flush CPU')
            assert emu.memory('SPIRAM',0x15000,2084)==expected_video,(name,'flush PPU')
            stop('spy_runtime_setup_complete')
            assert read('spy_runtime_phase')==b'\5' and read('spy_runtime_status')==b'\0'
            assert emu.memory('SPIRAM',0x1005d,1)==bytes([level])
            check_picture('rooms',beam=(mode,level) in ((0,0),(2,7)))
            emu.command('CLEAR_INPUT 0');emu.frames(10)
            snapshot=emu.memory('SPIRAM',0x10000,2048);emu.frames(10)
            assert emu.memory('SPIRAM',0x10000,2048)==snapshot,'Setup checkpoint must remain quiescent'
            assert emu.memory('FLASH',0,65536)==flash,'Program flash changed'
            assert emu.memory('SPIRAM',0,len(payload))==payload
            after=emu.memory('SRAM',stack_start&4095,len(stack_guard))
            margin=next((i for i,(a,b) in enumerate(zip(after,stack_guard)) if a!=b),len(stack_guard));assert margin>=16,(name,'stack margin',margin)
            reports.append({'mode':mode,'level':level,'cache_tiles':read('spy_stream_cache_used')[0],
                            'native_source_prefix_checked':True,'native_initial_sprite_sequence_checked':True,
                            'original_flush_ticks':ticks,'untouched_stack_margin_observed':margin})
            print('PASS: packaged runtime',name,'source setup and full picture',flush=True)
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    report={'passed':True,'scope':__doc__,'rom_sha256':rom.digest,'sources':hashes,'elf_sha256':sha256(elf.read_bytes()).hexdigest(),
            'uze_sha256':sha256(uze.read_bytes()).hexdigest(),'cases':len(reports),'beam_pixels':beam_pixels,
            'picture_pixels_compared':picture_pixels,
            'source_state_bytes_compared_per_boundary':3972,'program_flash_unchanged':True,
            'deployment_files_required':1,'gameplay_implemented':False,'cases_detail':reports,'calls':calls}
    report['metadata_probe_cases']=16 if not args.title_only else 0
    filename='title-report.json' if args.title_only else 'report.json' if args.matrix else 'quick-report.json'
    write_if_changed(directory/filename,json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--matrix',action='store_true');p.add_argument('--title-only',action='store_true')
    main(p.parse_args())
