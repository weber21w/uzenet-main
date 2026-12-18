#!/usr/bin/env python3
"""Verify partial presentation saves, resident bytes, and full cache checkpoints."""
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
    paths=('src/frame_cache.S','tests/frame_cache_fixture.S','tools/check_frame_cache.py',
           'src/ram13_config.h','src/storage_config.h','src/state_access.h','src/frame_dirty.S')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,sy=build(a,'frame-cache',(*paths[:2],'src/frame_dirty.S',str(Path(a.kernel).resolve()/'spiram.s')),
        ('-DSPY_RAM13=1','-DSPY_BANKED_STATE=1','-DSPY_STATE_ZP=0xd9c',
         '-DSPY_STATE_PAGE4=0xe9c','-DSPY_STATE_PAGE7=0xf1c',
         '-Wl,--undefined=spy_state_load,--undefined=spy_state_commit,--undefined=spy_r13_state_save,--undefined=spy_r13_state_resume'))
    addr=lambda n:sy[n]&65535
    rng=random.Random(0x384416);rows=[]
    with Emulator(a.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as emu:
        def stop(n):
            emu.command(f'RUN_TO {sy[n]//2}');emu.wait()
            return emu.command('READ_REGS')
        stop('cache_ready')
        def call(n):
            stop('cache_ready');write_memory(emu,'SRAM',addr('cache_target'),struct.pack('<H',sy[n]//2))
            probe={r:(r*73+len(rows)*17)&255 for r in (*range(2,18),28,29)}
            emu.commands(f'WRITE_REG R{r} {v}' for r,v in probe.items())
            out=stop('cache_done')
            assert all(out['regs'][r]==v for r,v in probe.items()) and out['regs'][1]==0,(n,'ABI')
        guard=rng.randbytes(60);write_memory(emu,'SRAM',0xf3c,guard)
        for warm in (0,1):
            for control in range(256):
                hot=bytearray(rng.randbytes(416));hot[0]=control
                canonical=bytearray(rng.randbytes(2048));expected=bytearray(canonical)
                write_memory(emu,'SRAM',0xd9c,hot)
                write_memory(emu,'SPIRAM',0x10000,canonical)
                write_memory(emu,'SRAM',addr('spy_r13_preflight_ready'),bytes([warm]))
                call('spy_r13_state_save')
                length=128 if not warm or control&32 else 64
                assert emu.memory('SRAM',0xd99,1)==bytes([length]),(warm,control,'borrowed length')
                expected[:256]=hot[:256];expected[0x400:0x400+length]=hot[256:256+length]
                assert emu.memory('SPIRAM',0x10000,2048)==expected,(warm,control,'canonical writes')
                # Simulate only the storage actually lent to the renderer.
                write_memory(emu,'SRAM',0xd9c,rng.randbytes(256+length))
                call('spy_r13_state_resume')
                assert emu.memory('SRAM',0xd9c,416)==hot,(warm,control,'resident cache restore')
                assert emu.memory('SRAM',0xf3c,60)==guard,'device state touched'
                assert emu.memory('SRAM',addr('spy_m13_state_valid'),1)==b'\1'
                rows.append(dict(warm=warm,control=control,bytes_each_way=256+length))
            print(f'PASS: presentation cache warm={warm}, all 256 controls and ABI',flush=True)
        for _ in range(8):
            hot=rng.randbytes(416);canonical=bytearray(rng.randbytes(2048))
            write_memory(emu,'SRAM',0xd9c,hot);write_memory(emu,'SPIRAM',0x10000,canonical)
            call('spy_state_commit')
            canonical[:256]=hot[:256];canonical[0x400:0x480]=hot[256:384];canonical[0x7a0:0x7c0]=hot[384:]
            assert emu.memory('SPIRAM',0x10000,2048)==canonical,'full checkpoint'
            write_memory(emu,'SRAM',0xd9c,rng.randbytes(416))
            write_memory(emu,'SRAM',addr('spy_room_index_valid'),b'\1');call('spy_state_load')
            assert emu.memory('SRAM',addr('spy_room_index_valid'),1)==b'\0','full reload retained cold scalar cache'
            assert emu.memory('SRAM',0xd9c,416)==hot,'full reload'
        assert emu.memory('SRAM',0xf3c,60)==guard
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,sources=hashes,presentation_cases=len(rows),
                full_checkpoint_cases=8,canonical_bytes_compared_per_save=2048,rows=rows,
                fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest())
    write_if_changed(elf.parent/'report.json',json.dumps(report,indent=2)+'\n')
    print('PASS: 512 partial-cache round trips and 8 full checkpoints',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True)
    p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
