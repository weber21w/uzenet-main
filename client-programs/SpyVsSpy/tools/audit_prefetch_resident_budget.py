#!/usr/bin/env python3
"""Link audited gameplay/audio/sparse producers with the real pixel/prefetch kernel.

Diagnostic source-time/work callbacks remain. The receiver is partial, UART is
disabled and the allocating fixture is not a production SRAM/stack fit proof.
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
    path=ROOT/'data/tests/sparse-resident-budget/report.json';base=json.loads(path.read_text());assert base['passed']
    assert all(h(ROOT/p)==v for p,v in base['sources'].items()),'Stale sparse-producer baseline'
    kernel=Path(args.kernel).resolve();assert h(kernel/'spiram.s')==base['kernel_spiram_sha256']
    roots=('spy_video_prefetch','spy_sparse_prefetch_hsync','spy_sparse_prefetch_read','spy_sparse_video_prime')
    added=('src/platform.S','src/sparse_prefetch.S',str(kernel/'uzeboxVideoEngineCore.s'),str(kernel/'soundMixerNull.s'))
    # The pixel fixture fixes BSS at $0d01 because it has no initialized data.
    # This larger link has a .data alignment byte. Place BSS after .data so
    # even padding cannot alias live globals, and check every SRAM interval.
    script=ROOT/'data/tests/prefetch-resident-budget/link.ld'
    script.parent.mkdir(parents=True,exist_ok=True)
    link=(ROOT/'data/sparse-raster.ld').read_text()
    old='  .bss 0x800d01 : AT (ADDR (.bss))'
    assert link.count(old)==1
    write_if_changed(script,link.replace(old,'  .bss ADDR(.data) + SIZEOF(.data) : AT (ADDR (.bss))'))
    flags=tuple(v.replace('-Tdata=0x800900','-Tdata=0x800d01') for v in base['extra_flags'])
    flags+=('-DF_CPU=28636360UL','-I..','-I'+str(kernel),'-include','../src/prefetch_video_config.h',
        '-Wl,--section-start=.noinit=0x800100','-T'+str(script),
        '-Wl,'+','.join('--undefined='+r for r in roots))
    sources=tuple(dict.fromkeys((*base['compile_sources'],*added)))
    elf,symbols=build(args,'prefetch-resident-budget',sources,flags);assert set(roots)<=set(symbols)
    raw=subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True)
    sections={p[0]:int(p[1]) for line in raw.splitlines() if len(p:=line.split())==3 and p[0].startswith('.')}
    ranges={p[0]:[int(p[2])-0x800000,int(p[2])-0x800000+int(p[1])] for line in raw.splitlines()
        if len(p:=line.split())==3 and p[0] in ('.data','.bss','.noinit') and int(p[1])}
    ordered=sorted(ranges.values())
    assert all(0x100<=start<end<=0x1100 for start,end in ordered),ranges
    assert all(left[1]<=right[0] for left,right in zip(ordered,ordered[1:])),ranges
    program=sections.get('.text',0)+sections.get('.data',0)
    assert symbols['spy_sparse_video_source']==0x800100 and symbols['spy_sparse_video_lut']==0x800900
    caller={'source_clock_wave_state':25,'retained_upstream_mixer_state':24,'control_descriptor':14,'sparse_line_workspace':278}
    allocated=sum(end-start for start,end in ordered)+sum(caller.values())
    files=(*added,'src/prefetch_video_config.h','videoModeSpyPrefetch/videoMode.def.h','videoModeSpyPrefetch/scanout.S',
        'videoModeSpySparse/scanout.S','tools/audit_prefetch_resident_budget.py','data/sparse/scanline.inc','data/sparse-raster.ld',str(script.relative_to(ROOT)))
    hashes=dict(base['sources']);hashes.update({p:h(ROOT/p) for p in files})
    report=dict(passed=program<=61440 and allocated<=4096,scope=__doc__,sources=hashes,baseline_report_sha256=h(path),rom_sha256=base['rom_sha256'],
        fixture_elf_sha256=h(elf),fixture_program_bytes=program,remaining_before_missing_code=61440-program,
        fixture_bss_bytes=sections.get('.bss',0),fixture_noinit_bytes=sections.get('.noinit',0),
        fixture_data_bytes=sections.get('.data',0),sram_sections=ranges,sram_sections_disjoint=True,
        excluded_caller_buffers=caller,diagnostic_and_caller_sram_bytes=allocated,remaining_before_final_services_and_stack=4096-allocated,
        roots=(*base['roots'],*roots),compile_sources=sources,extra_flags=flags,
        source_time_and_work_callbacks_test_only=True,complete_spi_streamer_implemented=False,uart_enabled=False,
        full_game_sram_allocation_qualified=False,production_deadline_qualified=False)
    write_if_changed(elf.with_name('report.json'),json.dumps(report,indent=2)+'\n')
    print(f'Partial gameplay/audio/video/prefetch link: {program}/61440 program bytes; diagnostic/caller SRAM {allocated}/4096 before final services/stack')
    assert report['passed'],'Partial link exceeds current program or SRAM bounds'


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
