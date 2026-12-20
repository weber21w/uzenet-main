#!/usr/bin/env python3
"""Extend the verified partial gameplay/audio link with native sparse producers.

This is program sizing with diagnostic time/work callbacks and separately
counted caller buffers. No active raster, complete kernel/UART/stack allocation
or full-game fit/deadline claim. Both audio implementation roots are retained.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_fat import build
from rom import ROOT,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    path=ROOT/'data/tests/tone-resident-budget/report.json';baseline=json.loads(path.read_text());assert baseline['passed']
    assert all(h(ROOT/p)==v for p,v in baseline['sources'].items()), 'Stale baseline sizing sources'
    assert h(path.with_name('tone-resident-budget.elf'))==baseline['elf_sha256']
    kernel=Path(args.kernel).resolve()/'spiram.s';assert h(kernel)==baseline['kernel_spiram_sha256']
    added=('src/sparse_line.S','src/sparse_encode.S','src/sparse_palette.S','src/sparse_frame.S')
    roots=('spy_sparse_line','spy_sparse_encode','spy_sparse_palette','spy_sparse_frame')
    flags=(*baseline['extra_flags'],'-Wl,'+','.join('--undefined='+r for r in roots))
    elf,symbols=build(args,'sparse-resident-budget',(*baseline['compile_sources'],*added,str(kernel)),flags)
    assert set((*baseline['roots'],*roots))<=set(symbols)
    raw=subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True)
    sections={p[0]:int(p[1]) for line in raw.splitlines() if len(p:=line.split())==3 and p[0].startswith('.')}
    program=sections.get('.text',0)+sections.get('.data',0);assert program<=61440
    caller={'full_source_ram':2048,'palette_pair_lut':1025,'sparse_line_workspace':278,
        'source_clock_wave_state':25,'retained_upstream_mixer_state':24,'control_descriptor':14}
    bss=sections.get('.bss',0);total=bss+sum(caller.values())
    files=(*added,'src/sparse_config.h','src/sparse_frame.h','tools/audit_sparse_resident_budget.py',
        'data/sparse/pair-encode.bin','data/sparse/pair-vertices.bin','data/sparse/palette-indices.bin','data/stream/nes-dac.bin','data/stream/config.inc')
    sources=dict(baseline['sources']);sources.update({p:h(ROOT/p) for p in files})
    report=dict(passed=True,scope=__doc__,rom_sha256=baseline['rom_sha256'],sources=sources,
        baseline_report_sha256=h(path),kernel_spiram_sha256=h(kernel),elf_sha256=h(elf),roots=(*baseline['roots'],*roots),
        compile_sources=(*baseline['compile_sources'],*added,str(kernel)),extra_flags=flags,
        fixture_program_bytes=program,app_limit_bytes=61440,remaining_before_missing_code=61440-program,
        fixture_bss_bytes=bss,excluded_caller_buffers=caller,diagnostic_bss_plus_caller_buffers=total,
        remaining_internal_bytes_before_production_kernel_uart_stack=4096-total,
        source_time_and_work_callbacks_test_only=True,active_raster_implemented=False,
        complete_sram_allocation_qualified=False,production_gameplay_integrated=False,production_deadline_qualified=False)
    write_if_changed(elf.with_name('report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: partial gameplay/audio/sparse producer link {program}/61440 bytes; counted SRAM {total}/4096 before production kernel/UART/stack')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
