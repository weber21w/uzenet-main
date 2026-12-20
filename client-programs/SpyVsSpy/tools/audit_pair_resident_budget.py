#!/usr/bin/env python3
"""Size the common pair raster/decoder with the verified native producer/game roots.

The 278-byte producer workspace is counted once, as the two active pair rows
and metadata. This requires exclusive phase ownership. No complete allocation,
streaming deadline, UART/audio output or gameplay integration is qualified.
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
    base_path=ROOT/'data/tests/sparse-resident-budget/report.json';base=json.loads(base_path.read_text());assert base['passed']
    assert all(h(ROOT/p)==v for p,v in base['sources'].items())
    kernel=Path(args.kernel).resolve();assert h(kernel/'spiram.s')==base['kernel_spiram_sha256']
    directory=ROOT/'data/tests/pair-resident-budget';directory.mkdir(parents=True,exist_ok=True)
    script=directory/'link.ld';link=(ROOT/'data/sparse-raster.ld').read_text()
    old='  .bss 0x800d01 : AT (ADDR (.bss))';assert link.count(old)==1
    write_if_changed(script,link.replace(old,'  .bss ADDR(.data) + SIZEOF(.data) : AT (ADDR (.bss))'))
    roots=('spy_video_pairs','spy_pair_draw_line','spy_pair_video_prime','spy_sparse_pairs_read','spy_sparse_prefetch_begin')
    added=('src/platform.S','src/sparse_pairs.S','src/sparse_prefetch.S',str(kernel/'uzeboxVideoEngineCore.s'),str(kernel/'soundMixerNull.s'))
    flags=tuple(v.replace('-Tdata=0x800900','-Tdata=0x800d01') for v in base['extra_flags'])
    flags+=('-DF_CPU=28636360UL','-I..','-I'+str(kernel),'-include','../src/pair_video_config.h',
        '-Wl,--section-start=.noinit=0x800100','-T'+str(script),'-Wl,'+','.join('--undefined='+r for r in roots))
    sources=tuple(dict.fromkeys((*base['compile_sources'],*added)));elf,symbols=build(args,'pair-resident-budget',sources,flags)
    assert set(roots)<=set(symbols)
    assert symbols['spy_pair_source']==0x800100 and symbols['spy_pair_lut']==0x800900
    assert symbols['spy_pair_row1']-symbols['spy_pair_row0']==128
    assert symbols['spy_pair_palrow']-symbols['spy_pair_workspace']==256
    rows=subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True).splitlines()
    sizes={p[0]:int(p[1]) for line in rows if len(p:=line.split())==3 and p[0].startswith('.')}
    ranges={p[0]:[int(p[2])-0x800000,int(p[2])-0x800000+int(p[1])] for line in rows
        if len(p:=line.split())==3 and p[0] in ('.data','.bss','.noinit') and int(p[1])}
    ordered=sorted(ranges.values());assert all(0x100<=s<e<=0x1100 for s,e in ordered)
    assert all(l[1]<=r[0] for l,r in zip(ordered,ordered[1:]))
    caller={'source_clock_wave_state':25,'retained_upstream_mixer_state':24,'control_descriptor':14}
    allocated=sum(e-s for s,e in ordered)+sum(caller.values());program=sizes.get('.text',0)+sizes.get('.data',0)
    files=(*added,'src/pair_video_config.h','videoModeSpyPairs/scanout.S','videoModeSpyPairs/videoMode.def.h',
        'tools/audit_pair_resident_budget.py','tools/generate_pair_scanline.py','data/sparse/pair-scanline.inc','data/sparse-raster.ld',str(script.relative_to(ROOT)))
    hashes=dict(base['sources']);hashes.update({p:h(ROOT/p) for p in files})
    report=dict(passed=program<=61440 and allocated<=4096,scope=__doc__,sources=hashes,
        baseline_report_sha256=h(base_path),rom_sha256=base['rom_sha256'],fixture_elf_sha256=h(elf),
        fixture_program_bytes=program,remaining_before_missing_code=61440-program,
        sram_sections=ranges,sram_sections_disjoint=True,excluded_caller_buffers=caller,
        shared_workspace_bytes=278,workspace_and_active_rows_share_storage=True,exclusive_phase_ownership_required=True,
        diagnostic_and_caller_sram_bytes=allocated,remaining_before_final_services_and_stack=4096-allocated,
        roots=(*base['roots'],*roots),compile_sources=sources,extra_flags=flags,
        source_time_and_work_callbacks_test_only=True,active_spi_overlap_implemented=False,
        full_game_sram_allocation_qualified=False,production_deadline_qualified=False,uart_audio_output_integrated=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'Partial native game/pair raster link: {program}/61440 program bytes; {allocated}/4096 counted SRAM before final services/stack')
    assert report['passed']


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
