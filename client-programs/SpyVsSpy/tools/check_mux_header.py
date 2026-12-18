#!/usr/bin/env python3
"""Check structural MUXR2 header rejection before cache/palette publication.

Row pointers are trusted preplanned data, not validated by this header check.
This does not qualify a native field planner or hostile runtime input handling.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from build_mux_video import build
from check_fat import write_memory
from check_mux_field import field_input
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    args.fixture_name = 'mux-header'
    directory,elf,syms,deps = build(args)
    a = lambda n: syms[n] & 65535
    audit_path = ROOT/'data/tests/mux-plan/report.json'
    audit = json.loads(audit_path.read_text())
    assert audit['passed']
    row, = [r for r in audit['results'] if r['name'] == 'synthetic-83-00']
    valid = field_input(row)
    fields = (0,1,2,3,4,8,9,10,11,12,13,14,15,48,49,50,51,52,53)
    cases = []
    for offset in fields:
        bad = bytearray(valid);bad[offset] ^= 1
        cases.append((f'header-byte-{offset}',bytes(bad),2))
    for value in (2,255):
        bad = bytearray(valid);bad[54] = value
        cases.append((f'reset-flag-{value}',bytes(bad),2))
    bad = bytearray(valid);bad[6] = 0xe0
    cases.append(('unsupported-emphasis',bytes(bad),1))
    run = directory/'run';run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():dump.symlink_to('/dev/null')
    guards = [(a('mux_fg_cache'),bytes((i*37+19) & 255 for i in range(1571))),
        (a('mux_lut'),bytes((i*53+7) & 255 for i in range(1025))),
        (a('mux_palette_bands'),bytes((i*29+11) & 255 for i in range(240)))]
    results = []
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        stop('mux_field_ready')
        for name,data,status in cases:
            stop('mux_field_run')
            write_memory(emu,'SPIRAM',0x18000,data)
            for address,value in guards:write_memory(emu,'SRAM',address,value)
            stop('mux_field_done')
            assert emu.memory('SRAM',a('mux_field_status'),1) == bytes([status])
            assert emu.memory('SRAM',a('render_lines_count'),1) == b'\0'
            assert emu.memory('SRAM',a('mux_reset_calls'),1) == b'\0'
            for address,value in guards:
                assert emu.memory('SRAM',address,len(value)) == value, (name,hex(address))
            assert emu.memory('SPIRAM',0x18000,len(data)) == data
            results.append(dict(name=name,status=status,input_sha256=sha256(data).hexdigest()))
    paths = ('tools/check_mux_header.py','tools/check_mux_field.py','tools/build_mux_video.py',
        'tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py')
    report = dict(passed=True,scope=__doc__,sources={p:h(ROOT/p) for p in paths},
        dependencies={str(p):h(p) for p in deps},host_plan_report_sha256=h(audit_path),
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(results),results=results,cache_and_lookup_and_palette_destinations_preserved=True,
        rendering_never_enabled=True,row_pointers_independently_validated=False,gameplay_integrated=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(results)} native structural header/emphasis rejections without cache publication')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
