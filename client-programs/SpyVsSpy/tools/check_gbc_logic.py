#!/usr/bin/env python3
"""Verify native input, idle/walk tails, movement and graphics routine slices."""
import argparse
from pathlib import Path
import subprocess
import struct
import zlib
from gbc_port import ROOT,OUT,M14,digest,record
from emulator import Emulator


def main(a):
    d=OUT/'logic';out=OUT/'logic-runtime';out.mkdir(parents=True,exist_ok=True);elf=out/'SpyGbcLogicTest.elf'
    (out/'report.json').unlink(missing_ok=True)
    sources=[ROOT/'src/gbc_game_logic.S',ROOT/'tests/gbc_logic_fixture.S']
    bindings={str(p):digest(p) for p in [Path(__file__).resolve(),ROOT/'tools/emulator.py',*sources,*[d/n for n in
        ('source-report.json','tables.inc','layout.inc','vectors.inc','pad-vectors.bin','input-vectors.bin','walk-vectors.bin')]]}
    subprocess.run(['avr-gcc','-mmcu=atmega644','-g','-Os','-Wl,--gc-sections,--undefined=__do_clear_bss',
        '-x','assembler-with-cpp',*[str(p) for p in sources],'-o',str(elf)],cwd=ROOT/'default',check=True)
    subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    payload=b''.join((d/n).read_bytes() for n in ('pad-vectors.bin','input-vectors.bin','walk-vectors.bin'));dep=out/'vectors.bin';dep.write_bytes(payload)
    props=out/'logic.properties';props.write_text('name=Spy GBC - logic tests\nauthor=Uzebox port project\nyear=2026\ndescription=Native source-routine verification. No gameplay.\ndependency='+str(dep)+'\n')
    subprocess.run([str(a.packrom.resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),str(props)],check=True)
    uze=elf.with_suffix('.uze').read_bytes();size=struct.unpack_from('<I',uze,8)[0]
    assert size<=61440 and uze[0xf200:]==payload and set(uze[512+size:0xf200])<={255}
    assert zlib.crc32(uze[512:512+size])==struct.unpack_from('<I',uze,0x14e)[0]
    sy={s[2]:int(s[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(s:=l.split())==3}
    with Emulator(a.emulator,elf.with_suffix('.uze'),out/'emulator') as e:
        e.command(f'BREAK SET {sy["gbc_test_failure"]//2}');e.command(f'RUN_TO {sy["gbc_test_done"]//2}');e.wait()
        regs=e.command('READ_REGS')
        kind=e.memory('SRAM',sy['gbc_test_kind']&4095,1)[0]
        if kind:
            case=int.from_bytes(e.memory('SRAM',sy['gbc_test_case']&4095,2),'little')
            # Failure label stores diagnostics after the breakpoint.
            case=regs['r'][12]|regs['r'][13]<<8 if 'r' in regs else case
            record(out/'failure.json',dict(kind=kind,registers=regs,case=case,actor=list(e.memory('SRAM',sy['gbc_actors']&4095,64))))
        assert kind==0,('Native source-routine mismatch',kind,regs)
    import json
    src=json.loads((d/'source-report.json').read_text())
    assert all(digest(p)==h for p,h in bindings.items())
    record(out/'report.json',dict(passed=True,scope=__doc__,sources=bindings,source_reference=digest(d/'source-report.json'),
        input_vectors=src['input_vectors'],pad_mapping_vectors=src['pad_mapping_vectors'],walk_vectors=src['walk_vectors'],actor_bytes_compared=src['walk_vectors']*64,
        program_bytes=size,single_uze_bytes=len(uze),uze_sha256=digest(elf.with_suffix('.uze')),native_full_gameplay_qualified=False))
    print('PASS: native input',src['input_vectors'],'and actor-state',src['walk_vectors'],'source vectors')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--packrom',type=Path,default=Path('/home/datastream/dev/uzebox-master/bin/packrom'))
    p.add_argument('--emulator',default='/home/datastream/dev/cuzebox-ex/cuzebox');main(p.parse_args())
