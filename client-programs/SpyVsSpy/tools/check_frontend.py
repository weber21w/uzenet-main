#!/usr/bin/env python3
"""Check the shipped AVR options front end against original 6502 boundaries.

Source video-only waits match the current adapter. This checks native menu
semantics, physical controller conversion, complete pixels and bank transition;
it does not establish original NMI/audio timing or a gameplay handoff.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
from PIL import Image
from audit_reference import picture
from check_fat import write_memory
from check_graphics import GraphicsBus
from check_ppu import reference as video_reference
from check_raster256 import WIDTHS
from emulator import Emulator
from rom import ROOT, Rom, chr_pixels, source_rom, write_if_changed
from title_assets import TITLE_REFERENCE_RGB, dac


def reference(MPU, rom, start, state, video, pads):
    bus=GraphicsBus(rom,state,video,pads)
    cpu=MPU(memory=bus)
    cpu.pc,cpu.a,cpu.x,cpu.y,cpu.p,cpu.sp=start,0xa5,0,0,0x20,0xfd
    bus[0x1fe:0x200]=[255,0x6f]
    waits=samples=0
    for _ in range(3000000):
        waiting=(cpu.pc in (0xfe56,0xfedc) or
                 cpu.pc in (0x8284,0x828c,0xcb11,0xc683,0xc6d4,0xc6dc) and bus[7] or
                 cpu.pc==0x910a and bus[0x81] or cpu.pc==0x8ff2 and bus[7]&8 or
                 cpu.pc==0x829e and bus[0x84])
        if waiting:
            registers=bytes([bus.mask])+struct.pack('<H',bus.address)+bytes([bus.last_request])
            after,nt,palette,registers,_=video_reference(MPU,rom,bytes(bus[:2048]),bytes(bus.nametables),bytes(bus.palette),registers)
            bus[:0x160],bus[0x200:2048]=after[:0x160],after[0x200:]
            bus.nametables[:],bus.palette[:]=nt,palette
            bus.mask,bus.address,bus.last_request=registers[0],int.from_bytes(registers[1:3],'little'),registers[3]
            waits+=1
        if cpu.pc==0x80a6: samples+=1
        cpu.step()
        if cpu.pc==0xe5ab:
            registers=bytes([bus.mask])+struct.pack('<H',bus.address)+bytes([bus.last_request])
            return bytes(bus[:2048]),bytes(bus.nametables)+bytes(bus.palette)+registers,waits,samples
    raise AssertionError(('Source boundary not reached',hex(start),hex(cpu.pc)))


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom())
    elf=ROOT/f'default/{args.target}.elf'
    uze=elf.with_suffix('.uze')
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output(
        [args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    assert symbols['spy_menu_rom_tiles']==0x2000
    directory=ROOT/'data/tests/frontend'
    sources=('src/frontend.S','src/pad_convert.S','src/options_frame.S','src/cold_title.S','src/raster256_main.S',
             'src/platform.S','videoModeSpy256/scanout.S','tools/menu_screen_assets.py',
             'tools/assets.py','tools/raster_link.py','tools/check_frontend.py')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in sources}
    results=[]
    presentations=[]
    states=set()
    trace=sha256()
    beam_pixels=0
    with Emulator(args.emulator,uze,directory/'emulator',filename='SpyVsSpy.uze') as emu:
        def address(name): return symbols[name]&65535
        def byte(name): return emu.memory('SRAM',address(name),1)[0]
        def loaded_state():
            state=bytearray(emu.memory('SPIRAM',0x10000,2048))
            state[:256]=emu.memory('SRAM',address('spy_oam'),256)
            hot=emu.memory('SRAM',address('spy_line_admission'),160)
            state[0x400:0x480],state[0x7a0:0x7c0]=hot[:128],hot[128:]
            return bytes(state)
        def stop(name):
            emu.command(f'RUN_TO {symbols[name]//2}')
            emu.wait()
        def check_call(name,start):
            stop(name)
            before=loaded_state()
            video=emu.memory('SPIRAM',0x15000,2084)
            pads=emu.memory('SRAM',address('spy_frontend_pads'),2)+b'\0'
            expected,expected_video,waits,samples=reference(MPU,rom,start,before,video,pads)
            trace.update(struct.pack('<H',start)+before+video+pads+expected+expected_video)
            old=emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait()
            new=emu.command('READ_REGS')
            assert new['regs'][24]==0,(name,'native error')
            for reg in (*range(2,18),28,29): assert old['regs'][reg]==new['regs'][reg],(name,'ABI',reg)
            assert new['regs'][1]==0
            actual=loaded_state()
            assert actual[:0x160]+actual[0x200:]==expected[:0x160]+expected[0x200:],(
                name,'CPU state',[(hex(i),a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b and not 0x160<=i<0x200][:16])
            assert emu.memory('SPIRAM',0x15000,2084)==expected_video,(name,'PPU state')
            results.append({'function':name,'pads':list(pads),'video_waits':waits,'pad_samples':samples,
                            'elapsed_avr_cycles_including_interrupts':new['cycle']-old['cycle']})
            return pads[:2]
        def expected_pixels():
            cpu=bytearray(65536)
            cpu[:2048]=emu.memory('SPIRAM',0x10000,2048)
            ppu=bytearray(16384)
            video=emu.memory('SPIRAM',0x15000,2084)
            ppu[0x2000:0x2800],ppu[0x3f00:0x3f20]=video[:2048],video[2048:2080]
            _,pixels,_=picture(chr_pixels(rom.chr),cpu,ppu)
            return bytes(dac(TITLE_REFERENCE_RGB[c]) for c in pixels),cpu
        def check_beam(expected,name):
            nonlocal beam_pixels
            full=bytearray()
            previous=None
            emu.command('VIDEO_BEAM ENABLE')
            for y in range(240):
                emu.command(f'RASTER_BREAK SET {y+9} 1800');emu.wait()
                beam=emu.command('VIDEO_BEAM READ 0 1820')
                row=expected[y*256:(y+1)*256]
                expanded=bytes(c for x,c in enumerate(row) for _ in range(WIDTHS[x%8]))
                actual=bytes(beam['pixels'][299:1771])
                assert actual==expanded,(name,'beam',y,[(x,a,b) for x,(a,b) in enumerate(zip(actual,expanded)) if a!=b][:8])
                assert beam['pixels'][1771:1800]==[0]*29,(name,'cutoff',y)
                if previous is not None: assert beam['line_start_abs']-previous==1820,(name,'cadence',y)
                previous=beam['line_start_abs']
                offset=0
                for x in range(256):
                    full.append(actual[offset+WIDTHS[x%8]//2]);offset+=WIDTHS[x%8]
            emu.command('RASTER_BREAK CLEAR')
            rgb=bytes(c for v in full for c in ((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*255//3))
            Image.frombytes('RGB',(256,240),rgb).save(directory/(name+'.png'))
            beam_pixels+=len(full)
        def present(beam=None):
            stop('spy_menu_project')
            old=emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait()
            new=emu.command('READ_REGS')
            assert new['regs'][24]==0,'Menu projection rejected original OAM'
            expected,cpu=expected_pixels()
            assert emu.memory('SPIRAM',0x15000,1024)==(ROOT/'data/menu-screen/nametable.bin').read_bytes()
            assert byte('spy_rom_bank_xor')==0x30
            vram=emu.memory('SRAM',0x900,990)
            assert vram[32::33]==bytes([63])*30
            palette=emu.memory('SRAM',0x800,256)
            patterns=flash[0x2000:0x3000]
            actual=bytearray()
            for y in range(240):
                for tx in range(32):
                    tile=vram[y//8*33+tx]
                    assert 128<=tile<163,('Unexpected menu tile',tile)
                    row=patterns[(tile-128)*32+(y%8)*4:(tile-128)*32+(y%8)*4+4]
                    actual.extend(c for p in row for c in (palette[p],palette[p+1]))
            assert bytes(actual)==expected,('Menu pixels',cpu[0x7af],cpu[0x7b0],[(i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b][:8])
            live=sum(cpu[i]!=240 for i in range(0x200,0x300,4))
            presentations.append({'mode':cpu[0x7af],'level':cpu[0x7b0],'live_sprites':live,
                                  'projection_avr_cycles_including_interrupts':new['cycle']-old['cycle']})
            states.add((cpu[0x7af],cpu[0x7b0]))
            assert emu.memory('SRAM',0x7e0,32)==bytes([254])*32
            if beam: check_beam(expected,beam)
            return live
        def raw_to_nes(raw):
            return ((raw>>8&1)<<7)|((raw&1)<<6)|((raw>>2&1)<<5)|((raw>>3&1)<<4)|((raw>>4&1)<<3)|((raw>>5&1)<<2)|((raw>>6&1)<<1)|(raw>>7&1)
        def sample(raw=0,raw2=0,beam=None):
            emu.command(f'SET_INPUT 0 {raw} 100000')
            emu.command(f'SET_INPUT 1 {raw2} 100000')
            # CUzeBox filters opposing directions in its serial pad device:
            # Up wins over Down and Left wins over Right. Production AVR
            # conversion itself preserves every received direction bit.
            def filtered(value):
                if value&48==48: value&=~32
                if value&192==192: value&=~128
                return raw_to_nes(value)
            wanted=bytes([filtered(raw),filtered(raw2)])
            for _ in range(3):
                pads=check_call('spy_options_step_e5b0',0xe5b0)
                live=present(beam if pads==wanted else None)
                if pads==wanted: return live
            raise AssertionError(('Hardware input not sampled',raw,raw2,list(pads),list(wanted)))
        def pulse(raw):
            sample(raw);sample()
        stop('main')
        stack_start=address('__bss_end')
        stack_guard=bytes([0xa7])*(0x10e0-stack_start)
        # This CUzeBox API exposes the physical SRAM array modulo $1000;
        # the AVR stack's $1000..$10DF bytes occupy API offsets $000..$0DF.
        lower=0x1000-stack_start
        write_memory(emu,'SRAM',stack_start,stack_guard[:lower])
        write_memory(emu,'SRAM',0,stack_guard[lower:])
        flash=emu.memory('FLASH',0,65536)
        assert flash[0x2000:0x3000]==(ROOT/'data/menu-screen/rom-tiles.bin').read_bytes()
        emu.command('SD_RESET');emu.frames(200)
        assert byte('spy_frontend_phase')==byte('spy_frontend_status')==0
        emu.command('SET_INPUT 0 8 5');emu.frames(4)
        assert byte('spy_frontend_phase')==1
        emu.command('CLEAR_INPUT 0')
        check_call('spy_options_prepare_e56e',0xe56e)
        check_call('spy_options_step_e5b0',0xe5b0)
        present('options-initial')
        print('PASS: shipped native title/options transition and initial full beam',flush=True)
        for _ in range(7): pulse(128)
        pulse(128)  # upper bound
        pulse(32)   # mode 1
        for _ in range(7): pulse(64)
        pulse(64)   # lower bound
        pulse(32)   # mode 2
        for _ in range(7): pulse(128)
        sample(0,beam='options-mode2-level7')
        assert states=={(m,l) for m in range(3) for l in range(8)},states
        print('PASS: original/native boundaries and complete pictures for all 24 selections',flush=True)
        # Select draws both cursor positions on its edge; hold must not repeat.
        assert sample(4,beam='options-select-edge')==10
        sample(4);sample(4);sample()
        for raw in (1,256,2,512,1024,2048,16,48,192): pulse(raw)
        sample(0,4095);sample()
        sample(8)
        emu.frames(10)
        assert byte('spy_frontend_phase')==4 and byte('spy_frontend_status')==0
        assert emu.memory('SPIRAM',0x10795,1)==b'\xff'
        confirmed=emu.memory('SPIRAM',0x10000,2048)
        emu.frames(10)
        assert emu.memory('SPIRAM',0x10000,2048)==confirmed
        assert emu.memory('SPIRAM',0,len(payload:=(ROOT/'data/SpyVsSpy.dat').read_bytes()))==payload
        assert emu.memory('FLASH',0,65536)==flash,'Program flash changed at runtime'
        stack_after=emu.memory('SRAM',stack_start,lower)+emu.memory('SRAM',0,len(stack_guard)-lower)
        untouched=next((i for i,(a,b) in enumerate(zip(stack_guard,stack_after)) if a!=b),len(stack_guard))
        assert untouched>=16,('Stack approached static storage',untouched)
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in sources}
    report={'passed':True,'scope':__doc__,'rom_sha256':rom.digest,'uze_sha256':sha256(uze.read_bytes()).hexdigest(),
            'elf_sha256':sha256(elf.read_bytes()).hexdigest(),'sources':hashes,'trace_sha256':trace.hexdigest(),
            'native_source_boundary_calls':len(results),'bytes_compared_per_call':3972,
            'all_mode_level_pairs_checked':len(states),'decoded_native_pixels_checked':len(presentations)*61440,
            'actual_avr_beam_pixels_checked':beam_pixels,'line_cycles':1820,'full_oam_checked':True,
            'title_to_options_bank_transition_checked':True,'confirmation_stops_before_gameplay':True,
            'program_flash_unchanged':True,'untouched_stack_margin_bytes_observed':untouched,
            'emulator_opposing_direction_filter_accounted_for':True,
            'original_source_timing_implemented':False,'gameplay_implemented':False,
            'calls':results,'presentations':presentations}
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(results)} original/native boundary calls, all 24 selections, {beam_pixels} beam pixels',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True)
    p.add_argument('--target',default='SpyVsSpy')
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
