#!/usr/bin/env python3
"""Compare cached room-index reads with canonical SPI across byte/burst writes."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
from check_fat import build,write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed


def main(a):
    paths=('src/frame_ppu.S','src/frame_dirty.S','tests/room_cache_fixture.S','tools/check_room_cache.py',
           'src/state_access.h','src/storage_config.h','src/mode13_config.h')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,sy=build(a,'room-cache',(*paths[:3],str(Path(a.kernel).resolve()/'spiram.s')),
        ('-DSPY_BANKED_STATE=1','-DSPY_RAM13=1','-DSPY_STATE_ZP=0xd9c',
         '-DSPY_STATE_PAGE4=0xe9c','-DSPY_STATE_PAGE7=0xf1c',
         '-Wl,--wrap=SpiRamReadU8,--wrap=SpiRamWriteU8,--wrap=SpiRamWriteFrom'))
    addr=lambda n:sy[n]&65535
    rng=random.Random(0x057e);rows=[]
    with Emulator(a.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as emu:
        def stop(n):
            emu.command(f'RUN_TO {sy[n]//2}');emu.wait()
            return emu.command('READ_REGS')
        stop('room_ready');write_memory(emu,'SRAM',addr('spy_m13_state_valid'),b'\1')
        canonical=bytearray(emu.memory('SPIRAM',0,131072))
        def operation(kind,bank,address,data=b''):
            stop('room_ready')
            write_memory(emu,'SRAM',addr('room_command'),struct.pack('<BBHHB',kind,bank,address,len(data),data[0] if data else 0))
            if kind==2:write_memory(emu,'SRAM',0x200,data)
            if not kind:
                stop('__wrap_SpiRamReadU8')
                probe={r:(r*79+len(rows))&255 for r in (*range(2,22),*range(26,32))}
                emu.commands(f'WRITE_REG R{r} {v}' for r,v in probe.items())
                before=emu.command('READ_REGS')
            out=stop('room_done');physical=((bank&1)*65536+address)&131071
            if kind:
                for i,value in enumerate(data):canonical[(physical+i)&131071]=value
                # Confirm physical writes as well as subsequent cached reads.
                size=min(len(data),131072-physical)
                assert emu.memory('SPIRAM',physical,size)==data[:size]
                if size<len(data):assert emu.memory('SPIRAM',0,len(data)-size)==data[size:]
            else:
                assert emu.memory('SRAM',addr('room_result'),1)[0]==canonical[physical],(bank,hex(address),'stale cache')
                assert all(out['regs'][r]==v for r,v in probe.items()),'ReadU8 register ABI'
                assert out['regs'][22:24]==before['regs'][22:24] and out['regs'][25]==0 and out['regs'][1]==0
                rows.append(dict(bank=bank,address=address,value=canonical[physical]))
        operation(1,1,0x57e,b'\x95')
        emu.command('PROFILE CLEAR');emu.command('PROFILE ON')
        for _ in range(32):operation(0,1,0x57e)
        emu.command('PROFILE OFF')
        samples=emu.command(f"READ_PROFILE {sy['SpiRamReadU8']//2} 1")['samples']
        physical_reads=sum(s['hits'] for s in samples)
        assert physical_reads==0,'write-through room reads still access SPI'
        for value in (0,1,15,127,128,254,255,*[rng.randrange(256) for _ in range(32)]):
            operation(1,1,0x57e,bytes([value]));operation(0,1,0x57e);operation(0,3,0x57e)
            operation(1,3,0x57e,bytes([value^0x5a]));operation(0,1,0x57e)
            operation(1,1,0x57d,bytes([value]));operation(0,1,0x57e)
            operation(1,0,0x57e,bytes([value]));operation(0,0,0x57e);operation(0,1,0x57e)
        for bank,address,size in ((1,0x57d,1),(1,0x57d,2),(1,0x57e,1),(1,0x57f,1),
                                  (1,0x540,128),(1,0,1536),(1,0x4ff,128),
                                  (0,0xff00,1792),(1,0xff00,1792),(3,0x57e,3)):
            operation(2,bank,address,rng.randbytes(size))
            for read_bank in (1,3):operation(0,read_bank,0x57e);operation(0,read_bank,0x57e)
        write_memory(emu,'SRAM',addr('spy_m13_state_valid'),b'\0');operation(0,1,0x57e)
        write_memory(emu,'SRAM',addr('spy_m13_state_valid'),b'\1');operation(0,1,0x57e)
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,sources=hashes,reads=len(rows),rows=rows,
                repeated_write_through_reads=32,physical_spi_reads_for_repeated_reads=physical_reads,
                fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest())
    write_if_changed(elf.parent/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(rows)} canonical/ABI reads; byte writes, aliases, bank-crossing and wrapping bursts',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True)
    p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
