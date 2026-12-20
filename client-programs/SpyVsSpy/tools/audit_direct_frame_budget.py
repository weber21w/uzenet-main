#!/usr/bin/env python3
"""Retain the native direct-field producer alongside the preceding game/raster.

This adds no SRAM allocation. The resident FG cache, source-work scheduling,
runtime publication and networking are still missing; no full-game fit claim.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    base_path = ROOT/'data/tests/direct-video-resident-budget/report.json'
    base = json.loads(base_path.read_text())
    assert base['passed'] and all(h(ROOT/p) == v for p,v in base['sources'].items())
    protection = base['relaxation']
    for record in protection['objects']:
        assert h(record['source']) == record['source_sha256']
        assert h(record['object']) == record['object_sha256']
    assert h(protection['crt_fixed']) == protection['crt_fixed_sha256']
    directory = ROOT/'data/tests/direct-frame-resident-budget'
    directory.mkdir(parents=True,exist_ok=True)
    obj = directory/'direct_frame.o'
    source = ROOT/'src/direct_frame.S'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections',
        '-DSPY_SD_CONTEXT=spy_sd_context','-DSPY_SD_BUFFER=spy_sd_buffer',*protection['compile_flags'],
        '-Wa,-mno-link-relax','-x','assembler-with-cpp','-c',str(source),'-o',str(obj)],cwd=ROOT/'default',check=True)
    assert not int.from_bytes(obj.read_bytes()[36:40],'little') & 0x80
    elf = directory/'direct-frame-resident-budget.elf'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-nostartfiles','-Wl,--relax,--gc-sections,--undefined=__do_clear_bss',
        *protection['link_flags'][1:],'-Wl,--undefined=spy_direct_frame',protection['crt_fixed'],
        *(r['object'] for r in protection['objects']),str(obj),'-o',str(elf)],cwd=ROOT/'default',check=True)
    symbols = {p[2]:int(p[0],16) for line in subprocess.check_output(
        [args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split()) == 3}
    assert set(base['roots']) | {'spy_direct_frame'} <= set(symbols)
    sections = {p[0]:(int(p[1]),int(p[2])) for line in subprocess.check_output(
        [args.avr_prefix+'size','-A',str(elf)],text=True).splitlines() if len(p:=line.split()) == 3 and p[0].startswith('.')}
    program = sum(sections.get(n,(0,0))[0] for n in ('.text','.data'))
    memory = {n:[start-0x800000,start-0x800000+count] for n,(count,start) in sections.items()
        if n in ('.bss','.data','.noinit') and count}
    assert memory == base['sram_sections']
    paths = ('src/direct_frame.S','src/direct_frame.h','src/sparse_config.h','src/ppu_config.h',
        'tools/audit_direct_frame_budget.py')
    report = dict(passed=True,scope=__doc__,sources={p:h(ROOT/p) for p in paths},
        baseline_report_sha256=h(base_path),fixture_elf_sha256=h(elf),producer_object=str(obj),
        producer_object_sha256=h(obj),producer_link_relaxation_disabled=True,
        program_bytes=program,program_limit=61440,remaining_before_missing_code=61440-program,
        program_fits=program <= 61440,sram_sections=memory,
        counted_sram_before_services_and_stack=base['counted_sram_before_services_and_stack'],
        remaining_before_services_and_stack=base['remaining_before_services_and_stack'],
        roots=sorted(set(base['roots']) | {'spy_direct_frame'}),packaged=False,
        full_field_foreground_cache_implemented=False,full_game_fit_qualified=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'Partial native direct-field/game/raster link: {program}/61440 program bytes; {61440-program} before missing code',flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
