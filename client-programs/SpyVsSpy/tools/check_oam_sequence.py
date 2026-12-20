#!/usr/bin/env python3
"""Verify consecutive sparse OAM publications against original $9085 execution."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import sys
from check_fat import build, write_memory
from emulator import Emulator
from menu_oracle import reference
from frame_state_view import logical_state
from rom import ROOT, Rom, source_rom, write_if_changed


def main(a):
    if a.py65_path: sys.path.insert(0, str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    paths = ('src/oam_publish.S', 'src/frame_dirty.S', 'tests/oam_sequence_fixture.S',
             'tools/check_oam_sequence.py', 'src/source_abi.h', 'src/storage_config.h',
             'data/graphics-service-pointers.bin', 'tools/menu_oracle.py')
    hashes = {p: sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    pingpong=getattr(a,'pingpong',False)
    if pingpong: hashes.update({p:sha256((ROOT/p).read_bytes()).hexdigest() for p in ('src/frame_oam.S','tools/frame_state_view.py')})
    elf, sy = build(a, 'oam-pingpong' if pingpong else 'oam-sequence', (*paths[:3], *(['src/frame_oam.S'] if pingpong else []), str(Path(a.kernel).resolve()/'spiram.s')),
                    ('-DSPY_BANKED_STATE=1', '-DSPY_RAM13=1', *(['-DSPY_OAM_PINGPONG=1'] if pingpong else []),
                     '-Wl,--wrap=SpiRamWriteU8,--wrap=SpiRamWriteFrom,--wrap=SpiRamReadU8'))
    addr = lambda n: sy[n] & 65535
    rng = random.Random(0x908503)
    state = bytearray(rng.randbytes(2048))
    video = bytes(2084)
    rom = Rom.read(source_rom())
    rows = []
    with Emulator(a.emulator, elf.with_suffix('.uze'), elf.parent/'emulator') as emu:
        def stop(n):
            emu.command(f'RUN_TO {sy[n]//2}'); emu.wait()
            return emu.command('READ_REGS')
        stop('oam_ready')
        write_memory(emu, 'SPIRAM', 0x10000, state)

        def operation(kind, address=0, data=b'', bank=1):
            stop('oam_ready')
            write_memory(emu, 'SRAM', addr('oam_operation'), bytes([kind])+struct.pack('<HHBB', address, len(data), data[0] if data else 0,bank))
            if kind in (2,3): write_memory(emu, 'SRAM', 0x200, data)
            before = stop('oam_done')
            if kind in (1,2,3):
                for i,value in enumerate(data):
                    logical=(((bank&1)<<16)+address+i)&0x1ffff
                    if 0x10000<=logical<0x10800: state[logical-0x10000]=value
            if kind in (1,2):
                assert (before['regs'][24],before['regs'][22],before['regs'][23])==(bank,address&255,address>>8),('SDK write ABI',kind,address)
                assert before['regs'][20]==(data[0] if kind==1 else 0) and (kind==1 or before['regs'][21]==2),('SDK source ABI',kind,address)
            return before

        def publish(label):
            expected, _, _, _, _, _ = reference(MPU, rom, (0x9085, 'spy_oam_publish_9085', None),
                                                0, 0, state, video, bytes(3))
            start = stop('oam_ready')
            write_memory(emu, 'SRAM', addr('oam_operation'), b'\0')
            # Verify the public callee-saved ABI on every extent, including 0.
            probe = {r: (r*43+len(rows)) & 255 for r in (*range(2,18),28,29)}
            emu.commands(f'WRITE_REG R{r} {v}' for r,v in probe.items())
            end = stop('oam_done')
            assert all(end['regs'][r] == v for r,v in probe.items()) and end['regs'][1] == 0, (label, 'ABI')
            actual = logical_state(emu.memory('SPIRAM', 0x10000, 2048), sy, lambda p,n:emu.memory('SRAM',p,n))
            if pingpong:
                operation(4)
                assert emu.memory('SRAM',0x200,512)==bytes(actual[0x200:0x400]),(label,'scalar logical reads')
            assert actual[:0x160]+actual[0x200:] == expected[:0x160]+expected[0x200:], (label,
                [(hex(i), x, y) for i,(x,y) in enumerate(zip(actual,expected)) if x!=y and not 0x160<=i<0x200][:16])
            state[:] = expected
            rows.append(dict(name=label, clocks=end['cycle']-start['cycle'],
                             next_visible_extent=emu.memory('SRAM',addr('spy_oam_stage_prefix' if pingpong else 'spy_oam_previous_extent'),1)[0]))

        publish('initial-unknown-full-copy')
        publish('erase-previous-list')
        publish('empty-no-writes')
        for count in (1,2,7,8,9,17,28,40,63,64,28,8,1,0):
            if count:
                data = bytearray(rng.randbytes(4*count))
                data[::4] = bytes([40])*count
                operation(2, 0x300, bytes(data))
            publish(f'list-{count}')
            publish(f'clear-{count}')
        if pingpong:
            for count in (28,28,28,20,20,32,32,0,0,64,64,7,7,7):
                if count: operation(3,0x300,rng.randbytes(4*count))
                publish(f'native-records-{count}')
            # A gap in known full-record writes must materialize the suffix.
            operation(3,0x340,rng.randbytes(8));publish('noncontiguous-records')
            for _ in range(3):
                operation(3,0x300,rng.randbytes(112));publish('steady-records-28')
            assert rows[-1]['clocks']<1000,rows[-1]
        # A count byte is deliberately irrelevant: raw writes determine extent.
        for offset in range(256):
            operation(1, 0x300+offset, bytes([rng.randrange(256)]))
            publish(f'partial-record-{offset}')
        # Burst boundaries, a non-Y-only burst, and writes across the staging end.
        for address,length in ((0x301,2),(0x31f,3),(0x3fd,3),(0x3fe,7),
                               (0x200,1),(0x2ff,2),(0x1ff,2),(0x100,257),(0,256),(0,513)):
            operation(2, address, rng.randbytes(length))
            publish(f'burst-{address:04x}-{length}')
        for i in range(192):
            address = rng.randrange(0x200,0x400)
            length = min(rng.randrange(1,49),0x800-address)
            operation(2 if length>1 else 1,address,rng.randbytes(length))
            publish(f'random-{i}')
        if not pingpong: assert emu.memory('SRAM',addr('spy_oam_extent_valid'),1) == b'\1'
        if pingpong:
            for bank,address,data in ((3,0x305,b'\x27'),(3,0x2ff,rng.randbytes(6)),
                (0,0xfff0,rng.randbytes(548)),(1,0xfff0,rng.randbytes(548)),
                (1,0,rng.randbytes(513)),(1,0x1ff,rng.randbytes(513))):
                operation(1 if len(data)==1 else 2,address,data,bank)
                publish(f'bank-{bank}-burst-{address:04x}-{len(data)}')
    assert hashes == {p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    # Exchange starts with an O(1) publication; the old copy backend starts
    # with a full page. Steady native-record publications have their own bound.
    if not pingpong: assert rows[2]['clocks'] < rows[0]['clocks']//4
    report = dict(passed=True, scope=__doc__, sources=hashes, rom_sha256=rom.digest,
                  fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(), cases=len(rows),
                  canonical_bytes_compared_per_publication=1888, excluded_source_stack='$0160..$01FF', results=rows)
    write_if_changed(elf.parent/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(rows)} consecutive OAM publications, canonical RAM outside source stack and ABI',flush=True)


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True);p.add_argument('--py65-path')
    p.add_argument('--pingpong',action='store_true')
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
