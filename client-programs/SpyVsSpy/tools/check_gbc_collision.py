#!/usr/bin/env python3
"""Verify native initial-room collision and source doorway exit contracts."""
import argparse
from pathlib import Path
import subprocess
import json
import struct
import zlib
from gbc_port import ROOT,OUT,digest,record
from emulator import Emulator


def main(a):
    d=OUT/'collision';out=OUT/'collision-runtime';out.mkdir(parents=True,exist_ok=True);elf=out/'SpyGbcCollisionTest.elf';(out/'report.json').unlink(missing_ok=True)
    (out/'failure.json').unlink(missing_ok=True)
    sources=[ROOT/'src/gbc_game_logic.S',ROOT/'src/gbc_collision.S',ROOT/'tests/gbc_collision_fixture.S']
    bindings={str(p):digest(p) for p in [Path(__file__).resolve(),ROOT/'tools/emulator.py',*sources,
        *[d/n for n in ('source-report.json','cells.bin','doors.bin','data.inc','query-vectors.bin','shape-vectors.bin','actor-vectors.bin','exit-vectors.bin','vectors.inc')],
        OUT/'logic/tables.inc',OUT/'logic/layout.inc']}
    subprocess.run(['avr-gcc','-mmcu=atmega644','-g','-Os','-Wl,--gc-sections,--undefined=__do_clear_bss','-x','assembler-with-cpp',*[str(p) for p in sources],'-o',str(elf)],cwd=ROOT/'default',check=True)
    subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    payload=b''.join((d/n).read_bytes() for n in ('cells.bin','doors.bin','query-vectors.bin','shape-vectors.bin','actor-vectors.bin','exit-vectors.bin'))
    dep=out/'collision-data.bin';dep.write_bytes(payload);props=out/'collision.properties';props.write_text('name=Spy GBC - collision tests\nauthor=Uzebox port project\nyear=2026\ndescription=Native collision/source exit verification. No gameplay.\ndependency='+str(dep)+'\n')
    subprocess.run([str(a.packrom.resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),str(props)],check=True)
    uze=elf.with_suffix('.uze').read_bytes();size=struct.unpack_from('<I',uze,8)[0]
    assert size<=61440 and uze[0xf200:]==payload and set(uze[512+size:0xf200])<={255}
    assert zlib.crc32(uze[512:512+size])==struct.unpack_from('<I',uze,0x14e)[0]
    sy={s[2]:int(s[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(s:=l.split())==3}
    with Emulator(a.emulator,elf.with_suffix('.uze'),out/'emulator') as e:
        e.command(f'BREAK SET {sy["gbc_collision_test_failure"]//2}');e.command(f'RUN_TO {sy["gbc_collision_test_done"]//2}');e.wait()
        kind=e.memory('SRAM',sy['gbc_collision_test_kind']&4095,1)[0]
        if kind:
            regs=e.command('READ_REGS');case=regs['regs'][12]|regs['regs'][13]<<8
            actor=e.memory('SRAM',sy['gbc_actors']&4095,64)
            record(out/'failure.json',dict(kind=kind,case=case,actor=list(actor),registers=regs))
        assert kind==0,('Native collision mismatch',kind,case if kind else None)
    src=json.loads((d/'source-report.json').read_text());assert all(digest(p)==h for p,h in bindings.items())
    record(out/'report.json',dict(passed=True,scope=__doc__,sources=bindings,
        vector_counts={k:src[k] for k in ('query_vectors','shape_vectors','actor_vectors','exit_vectors')},
        program_bytes=size,single_uze_bytes=len(uze),uze_sha256=digest(elf.with_suffix('.uze')),room_loading_qualified=False,full_gameplay_qualified=False))
    print('PASS: native collision and doorway contracts',src['query_vectors'],src['shape_vectors'],src['actor_vectors'],src['exit_vectors'])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--packrom',type=Path,default=Path('/home/datastream/dev/uzebox-master/bin/packrom'))
    p.add_argument('--emulator',default='/home/datastream/dev/cuzebox-ex/cuzebox');main(p.parse_args())
