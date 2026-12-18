#!/usr/bin/env python3
"""Compare native room/world map reconstruction with original-ROM execution."""
import argparse
from pathlib import Path
import subprocess
import struct
import zlib
import json
from gbc_port import ROOT,OUT,digest,record
from emulator import Emulator


def main(a):
    d=OUT/'rooms';out=OUT/'rooms-runtime';out.mkdir(parents=True,exist_ok=True);elf=out/'SpyGbcRoomsTest.elf'
    (out/'report.json').unlink(missing_ok=True);(out/'failure.json').unlink(missing_ok=True)
    sources=[ROOT/'src/gbc_rooms.S',ROOT/'tests/gbc_rooms_fixture.S']
    bindings={str(p):digest(p) for p in (Path(__file__).resolve(),ROOT/'tools/emulator.py',*sources,*[d/n for n in
        ('source-report.json','data.inc','config.inc','rectangles.bin','layout.bin','record-seeds.bin','door-seeds.bin',
         'vectors.inc','room-vectors.bin','door-vectors.bin','lookup-vectors.bin','primitive-vectors.bin')])}
    subprocess.run(['avr-gcc','-mmcu=atmega644','-g','-Os','-Wl,--gc-sections,--undefined=__do_clear_bss','-x','assembler-with-cpp',*[str(p) for p in sources],'-o',str(elf)],cwd=ROOT/'default',check=True)
    subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    payload=b''.join((d/n).read_bytes() for n in ('rectangles.bin','layout.bin','record-seeds.bin','door-seeds.bin','room-vectors.bin','door-vectors.bin','lookup-vectors.bin','primitive-vectors.bin'))
    dep=out/'room-data.bin';dep.write_bytes(payload);props=out/'rooms.properties';props.write_text('name=Spy GBC - room tests\nauthor=Uzebox port project\nyear=2026\ndescription=Native room reconstruction verification. No gameplay.\ndependency='+str(dep)+'\n')
    subprocess.run([str(a.packrom.resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),str(props)],check=True)
    uze=elf.with_suffix('.uze').read_bytes();size=struct.unpack_from('<I',uze,8)[0]
    assert size<=61440 and uze[0xf200:]==payload and set(uze[512+size:0xf200])<={255}
    assert zlib.crc32(uze[512:512+size])==struct.unpack_from('<I',uze,0x14e)[0]
    sy={s[2]:int(s[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(s:=l.split())==3}
    with Emulator(a.emulator,elf.with_suffix('.uze'),out/'emulator') as e:
        e.command(f'BREAK SET {sy["gbc_rooms_test_failure"]//2}');e.command(f'RUN_TO {sy["gbc_rooms_test_done"]//2}');e.wait()
        kind=e.memory('SRAM',sy['gbc_rooms_test_kind']&4095,1)[0]
        if kind:
            regs=e.command('READ_REGS');case=regs['regs'][12]|regs['regs'][13]<<8
            record(out/'failure.json',dict(kind=kind,case=case,registers=regs,tiles=list(e.memory('SRAM',sy['gbc_room_tiles']&4095,576))))
        assert kind==0,('Native room reconstruction mismatch',kind,case if kind else None)
    src=json.loads((d/'source-report.json').read_text());assert all(digest(p)==h for p,h in bindings.items())
    record(out/'report.json',dict(passed=True,scope=__doc__,sources=bindings,
        vector_counts={k:src[k] for k in ('room_vectors','door_vectors','lookup_vectors','primitive_crc_vectors')},
        room_plane_bytes_compared=src['room_vectors']*576,program_bytes=size,single_uze_bytes=len(uze),uze_sha256=digest(elf.with_suffix('.uze')),
        live_room_transitions_qualified=False,source_world_initialization_qualified=False,full_gameplay_qualified=False))
    print('PASS: native rooms',src['room_vectors'],'shared doors',src['door_vectors'],'layout',src['lookup_vectors'],'primitive CRCs',src['primitive_crc_vectors'])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--packrom',type=Path,default=Path('/home/datastream/dev/uzebox-master/bin/packrom'))
    p.add_argument('--emulator',default='/home/datastream/dev/cuzebox-ex/cuzebox');main(p.parse_args())
