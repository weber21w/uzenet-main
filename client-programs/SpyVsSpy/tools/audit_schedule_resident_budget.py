#!/usr/bin/env python3
"""Size field metadata/cached colors with the previously audited game/pair roots.

Diagnostic callbacks remain; cache publication and active SPI scheduling are
not integrated. The additional 246-byte cache is physically reserved. Stack
and final services remain unqualified.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_fat import build
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    base_path=ROOT/'data/tests/pair-resident-budget/report.json';base=json.loads(base_path.read_text());assert base['passed']
    assert all(h(ROOT/p)==v for p,v in base['sources'].items())
    assert h(base_path.with_name('pair-resident-budget.elf'))==base['fixture_elf_sha256']
    allocation=ROOT/'data/tests/schedule-resident-budget/cache.S';allocation.parent.mkdir(parents=True,exist_ok=True)
    write_if_changed(allocation,'.section .bss.spy_schedule_cache,"aw",@nobits\n.global spy_resident_schedule_cache\nspy_resident_schedule_cache: .skip 246\n')
    added=('src/sparse_schedule.S','src/sparse_palette_cache.S',str(allocation.relative_to(ROOT)))
    roots=('spy_sparse_schedule_load','spy_sparse_schedule_length','spy_sparse_palette_cache','spy_resident_schedule_cache')
    sources=(*base['compile_sources'],*added)
    flags=(*base['extra_flags'],'-Wl,'+','.join('--undefined='+v for v in roots))
    elf,symbols=build(args,'schedule-resident-budget',sources,flags);assert set(roots)<=set(symbols)
    rows=subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True).splitlines()
    sizes={p[0]:int(p[1]) for line in rows if len(p:=line.split())==3 and p[0].startswith('.')}
    ranges={p[0]:[int(p[2])-0x800000,int(p[2])-0x800000+int(p[1])] for line in rows
        if len(p:=line.split())==3 and p[0] in ('.data','.bss','.noinit') and int(p[1])}
    ordered=sorted(ranges.values());assert all(0x100<=s<e<=0x1100 for s,e in ordered)
    assert all(l[1]<=r[0] for l,r in zip(ordered,ordered[1:]))
    caller=base['excluded_caller_buffers'];allocated=sum(e-s for s,e in ordered)+sum(caller.values())
    program=sizes.get('.text',0)+sizes.get('.data',0)
    files=(*added,'src/sparse_schedule.h','tools/audit_schedule_resident_budget.py')
    hashes=dict(base['sources']);hashes.update({p:h(ROOT/p) for p in files})
    report=dict(passed=program<=61440 and allocated<=4096,scope=__doc__,sources=hashes,
        baseline_report_sha256=h(base_path),fixture_elf_sha256=h(elf),fixture_program_bytes=program,
        remaining_before_missing_code=61440-program,sram_sections=ranges,sram_sections_disjoint=True,
        metadata_cache_bytes=246,metadata_header_stack_bytes=64,palette_scratch_stack_bytes=48,excluded_caller_buffers=caller,
        diagnostic_and_caller_sram_bytes=allocated,remaining_before_final_services_and_stack=4096-allocated,
        roots=(*base['roots'],*roots),compile_sources=sources,extra_flags=flags,
        source_time_and_work_callbacks_test_only=True,active_spi_overlap_implemented=False,
        full_game_sram_allocation_qualified=False,production_deadline_qualified=False)
    write_if_changed(elf.with_name('report.json'),json.dumps(report,indent=2)+'\n')
    print(f'Partial native game/cache/pair link: {program}/61440 program bytes; {allocated}/4096 SRAM before final services/stack')
    assert report['passed']


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
