#!/usr/bin/env python3
"""Verify attribute publication reuse and invalidation against original $930C."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import sys
from check_fat import build,write_memory
from check_ppu import reference
from emulator import Emulator
from rom import ROOT,Rom,source_rom,write_if_changed


def main(a):
    if a.py65_path:sys.path.insert(0,str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    paths=['src/ppu_tick.S','src/state_cache.S','src/storage_spi.S','src/frame_dirty.S',
        'src/frame_oam.S','tests/ppu_fixture.S',str(Path(a.kernel).resolve()/'spiram.s')]
    bindings={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths+[
        'tools/check_attribute_cache.py','tools/check_ppu.py','src/state_access.h','src/source_abi.h','src/ppu_config.h','src/storage_config.h']}
    elf,sy=build(a,'ppu-attributes-cache',paths,('-DSPY_RAM13=1','-DSPY_R13_JOBS=1',
        '-DSPY_BANKED_STATE=1','-DSPY_OAM_PINGPONG=1','-DSPY_PPU_CACHE_FIXTURE=1',
        '-Wl,--wrap=SpiRamReadU8,--wrap=SpiRamWriteU8,--wrap=SpiRamWriteFrom'))
    adr=lambda n:sy[n]&65535
    rng=random.Random(0x9416);rom=Rom.read(source_rom());rows=[];clock_rows=[]
    with Emulator(a.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as emu:
        def stop(n):
            emu.command(f'RUN_TO {sy[n]//2}');emu.wait();r=emu.command('READ_REGS')
            assert r['pc']&32767==sy[n]//2,(n,r)
            return r
        def valid():return emu.memory('SRAM',adr('spy_frame_attributes_valid'),1)[0]
        stop('main');emu.command('SD_RESET');stop('ppu_run')
        state=bytearray(rng.randbytes(2048));state[0]=0x10;state[1]=0x1e;state[7]=8
        palette=bytearray(x&63 for x in rng.randbytes(32))
        for i in (0,4,8,12):palette[i+16]=palette[i]
        write_memory(emu,'SPIRAM',0x10000,state)
        write_memory(emu,'SPIRAM',0x15000,rng.randbytes(2048)+palette+bytes((0x1e,0,0,0)))
        def update(name,requests=8,expected_valid=1):
            stop('ppu_run');write_memory(emu,'SRAM',adr('attr_operation'),b'\0')
            # Only the request/control bytes are injected. Mutations of tracked
            # data below always execute the production scalar/burst wrappers.
            write_memory(emu,'SPIRAM',0x10007,bytes([requests]))
            before=emu.memory('SPIRAM',0x10000,2048);v=emu.memory('SPIRAM',0x15000,2084)
            expected,nt,pal,regs,_=reference(MPU,rom,before,v[:2048],v[2048:2080],v[2080:])
            start=emu.command('READ_REGS')['cycle'];end=stop('ppu_done')
            actual=emu.memory('SPIRAM',0x10000,2048)
            assert actual[:0x160]+actual[0x200:]==expected[:0x160]+expected[0x200:],(name,'source RAM')
            assert emu.memory('SPIRAM',0x15000,2084)==nt+pal+regs,(name,'PPU cache/cursor')
            assert valid()==expected_valid,(name,'attribute publication validity',valid(),expected_valid)
            rows.append(dict(name=name,clocks=end['cycle']-start))
        def mutate(bank,address,data,bulk=False):
            stop('ppu_run')
            write_memory(emu,'SRAM',adr('attr_operation'),bytes((2 if bulk else 1,))+struct.pack('<HHBB',address,len(data),data[0],bank))
            if bulk:write_memory(emu,'SRAM',0x200,data)
            stop('ppu_done');assert not valid(),('missed invalidation',bank,address,len(data))
        update('initial');update('unchanged')
        assert rows[1]['clocks']<rows[0]['clocks']-2500,rows
        for requests in (0x18,0x19,0x38,0x39):
            update(f'cached-attributes-before-lower-requests-{requests:02x}',requests)
        write_memory(emu,'SPIRAM',0x10000,b'\x14')
        update('increment32-must-use-scalar-publication',expected_valid=0)
        write_memory(emu,'SPIRAM',0x10000,b'\x10')
        update('increment1-revalidates-after-strided-publication')
        for bank,address in ((1,0x120),(3,0x15f),(1,0x53c0),(3,0x53ff)):
            mutate(bank,address,rng.randbytes(1));update(f'scalar-{bank}-{address:x}');update('retained')
        for bank,address,count in ((1,0x11f,3),(3,0x150,33),(1,0x53bf,3),
            (1,0x53e0,32),(1,0,513),(0,0xffe0,400)):
            mutate(bank,address,rng.randbytes(count),True)
            # A restore may change the control byte; keep the tested increment1
            # path explicit and independent from any injected data values.
            write_memory(emu,'SPIRAM',0x10000,b'\x10')
            update(f'burst-{bank}-{address:x}-{count}');update('retained')
        # Classify real NT scalar writes, including coalescing and dominance.
        # The policy follows the original clock's six digit destinations;
        # a full scene change must dominate any later clock-only write.
        clock_cells={0x5079,0x507b,0x507c,0x5219,0x521b,0x521c}
        for bank,address in ((b,p) for b in (1,3) for p in (*sorted(clock_cells),0x5078,0x507a,0x507d,0x5179,0x521a,0x5379)):
            for initial_dirty in (0,1,2):
                for old,new in ((0x30,0x39),(0x39,0x30),(0x35,0x35),(0x2f,0x30),(0x30,0x3a)):
                    stop('ppu_run')
                    write_memory(emu,'SPIRAM',0x10000+address,bytes([old]))
                    write_memory(emu,'SRAM',adr('spy_m13_bg_dirty'),bytes([initial_dirty]))
                    write_memory(emu,'SRAM',adr('attr_operation'),bytes((1,))+struct.pack('<HHBB',address,1,new,bank))
                    stop('ppu_done')
                    expected=initial_dirty if old==new else 2 if address in clock_cells and 0x30<=old<0x3a and 0x30<=new<0x3a and initial_dirty!=1 else 1
                    actual=emu.memory('SRAM',adr('spy_m13_bg_dirty'),1)[0]
                    assert actual==expected,('clock dirty classification',address,old,new,initial_dirty,actual,expected)
                    assert emu.memory('SPIRAM',0x10000+address,1)==bytes([new])
                    clock_rows.append(dict(bank=bank,address=address,old=old,new=new,prior=initial_dirty,dirty=actual))
        for bank in (1,3):
            for address,count in ((0x5079,1),(0x4fff,2),(0x57ff,2)):
                stop('ppu_run')
                write_memory(emu,'SRAM',adr('spy_m13_bg_dirty'),b'\2')
                write_memory(emu,'SRAM',0x200,bytes([0x35])*count)
                write_memory(emu,'SRAM',adr('attr_operation'),bytes((2,))+struct.pack('<HHBB',address,count,0,bank))
                stop('ppu_done')
                assert emu.memory('SRAM',adr('spy_m13_bg_dirty'),1)==b'\1',('NT burst did not dominate clock update',bank,address,count)
                assert emu.memory('SPIRAM',0x10000+address,count)==bytes([0x35])*count
                clock_rows.append(dict(bank=bank,address=address,bytes=count,prior=2,dirty=1))
    assert all(sha256((ROOT/p).read_bytes()).hexdigest()==h for p,h in bindings.items())
    write_if_changed(elf.parent/'report.json',json.dumps(dict(passed=True,sources=bindings,
        rom_sha256=rom.digest,fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),
        cases=len(rows),results=rows,clock_dirty_cases=len(clock_rows),clock_dirty_results=clock_rows),indent=2)+'\n')
    print('PASS:',len(rows),'original-ROM attribute-cache publications and invalidations',flush=True)
    print('PASS:',len(clock_rows),'clock-only/full NT invalidation sequences',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('kernel','packrom','emulator'):p.add_argument('--'+n,required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
