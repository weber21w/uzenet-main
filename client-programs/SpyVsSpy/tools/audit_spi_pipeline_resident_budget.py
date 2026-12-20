#!/usr/bin/env python3
"""Size write-first packet transport and bounded SPI/repeat-packet raster with all existing resident game/audio roots.

This is a partial link with diagnostic callbacks and both audio alternatives.
The 278-byte producer workspace aliases the 278-byte raw raster workspace under
exclusive phase ownership; the reused mixer has 24 separately allocated bytes.
The 96-byte persistent view uses those raw rows as 246-byte validation scratch.
Active streaming and final stack/services are absent.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from build_packed_budget import build
from generate_repeat_rx_scanline import generate
from generate_packed_scanline import generate_mixer
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    base_path=ROOT/'data/tests/sparse-resident-budget/report.json';base=json.loads(base_path.read_text())
    assert base['passed'] and all(h(ROOT/p)==v for p,v in base['sources'].items())
    assert h(base_path.with_name('sparse-resident-budget.elf'))==base['elf_sha256']
    kernel=Path(args.kernel).resolve();assert h(kernel/'spiram.s')==base['kernel_spiram_sha256']
    directory=ROOT/'data/tests/spi-pipeline-resident-budget';directory.mkdir(parents=True,exist_ok=True)
    write_if_changed(ROOT/'data/sparse/repeat-rx-scanline.inc',generate())
    write_if_changed(ROOT/'data/sparse/packed-mixer.inc',generate_mixer())
    script=directory/'link.ld';link=(ROOT/'data/sparse-raster.ld').read_text()
    old='  .bss 0x800d01 : AT (ADDR (.bss))';assert link.count(old)==1
    write_if_changed(script,link.replace(old,'  .bss ADDR(.data) + SIZEOF(.data) : AT (ADDR (.bss))'))
    allocation=directory/'cache.S'
    write_if_changed(allocation,'.section .bss.spy_view_cache,"aw",@nobits\n.global spy_resident_view_cache\nspy_resident_view_cache: .skip 96\n')
    roots=('spy_video_repeat_rx','spy_packed_hsync','spy_packed_prefix','spy_packed_draw_line','spy_pair_video_prime','spy_sparse_repeat',
           'spy_sparse_repeat_frame','spy_spi_pipeline_packet','spy_repeat_view_load',
           'spy_sparse_prefetch_begin','spy_sparse_prefetch_read','spy_sparse_packet_read','spy_sparse_schedule_load','spy_sparse_view_load','spy_sparse_view_palette',
           'spy_sparse_palette_cache','spy_resident_view_cache')
    added=('src/platform.S','src/sparse_prefetch.S','src/sparse_packet.S','src/sparse_repeat.S','src/sparse_repeat_frame.S','src/spi_pipeline.S','src/repeat_view.S','src/sparse_schedule.S','src/sparse_view.S','src/sparse_palette_cache.S',
           str(allocation.relative_to(ROOT)),str(kernel/'uzeboxVideoEngineCore.s'),'src/packed_mixer.S')
    flags=tuple(v.replace('-Tdata=0x800900','-Tdata=0x800d01') for v in base['extra_flags'])
    flags+=('-DF_CPU=28636360UL','-I..','-I'+str(kernel),'-include','../src/repeat_rx_video_config.h',
            '-Wl,--section-start=.noinit=0x800100','-T'+str(script),'-Wl,'+','.join('--undefined='+r for r in roots))
    sources=tuple(dict.fromkeys((*base['compile_sources'],*added)))
    elf,symbols,relaxation=build(args,'spi-pipeline-resident-budget',sources,flags)
    assert set((*base['roots'],*roots))<=set(symbols)
    assert symbols['spy_packed_source']==0x800100 and symbols['spy_packed_lut']==0x800900
    assert symbols['spy_pair_row1']-symbols['spy_pair_row0']==128
    assert symbols['spy_packed_lengths']+2-symbols['spy_packed_rows']==278
    assert symbols['spy_packed_audio']==symbols['spy_packed_rows']+278
    rows=subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True).splitlines()
    sizes={p[0]:int(p[1]) for line in rows if len(p:=line.split())==3 and p[0].startswith('.')}
    ranges={p[0]:[int(p[2])-0x800000,int(p[2])-0x800000+int(p[1])] for line in rows
            if len(p:=line.split())==3 and p[0] in ('.data','.bss','.noinit') and int(p[1])}
    ordered=sorted(ranges.values());assert all(0x100<=s<e<=0x1100 for s,e in ordered)
    assert all(l[1]<=r[0] for l,r in zip(ordered,ordered[1:]))
    caller={'source_clock_wave_state':25,'control_descriptor':14}
    allocated=sum(e-s for s,e in ordered)+sum(caller.values());program=sizes.get('.text',0)+sizes.get('.data',0)
    files=(*added,'src/repeat_rx_video_config.h','src/sparse_repeat_frame.h','src/sparse_schedule.h','src/sparse_view.h','videoModeSpyRepeatRx/scanout.S',
           'videoModeSpyRepeatRx/videoMode.def.h','tools/audit_spi_pipeline_resident_budget.py','tools/generate_repeat_rx_scanline.py','tools/generate_repeat_scanline.py','tools/build_packed_budget.py','tools/generate_packed_scanline.py',
           'tools/generate_sparse_scanline.py','data/sparse/repeat-rx-scanline.inc','data/sparse/packed-mixer.inc','data/sparse-raster.ld',str(script.relative_to(ROOT)))
    hashes=dict(base['sources']);hashes.update({p:h(ROOT/p) for p in files})
    report=dict(passed=program<=61440 and allocated<=4096,scope=__doc__,sources=hashes,
        baseline_report_sha256=h(base_path),rom_sha256=base['rom_sha256'],fixture_elf_sha256=h(elf),
        fixture_program_bytes=program,remaining_before_missing_code=61440-program,sram_sections=ranges,
        sram_sections_disjoint=True,excluded_caller_buffers=caller,raster_workspace_bytes=278,shared_producer_bytes=278,
        reused_mixer_bytes=24,visible_line_mixer_integrated=True,kernel_mixer_integrated=True,
        exclusive_phase_ownership_required=True,metadata_cache_bytes=96,temporary_schedule_bytes=246,temporary_schedule_aliases_raw_rows=True,
        metadata_header_stack_bytes=64,palette_scratch_stack_bytes=48,repeat_field_publisher_included=True,repeat_packet_transport_included=True,
        diagnostic_and_caller_sram_bytes=allocated,remaining_before_final_services_and_stack=4096-allocated,
        write_first_transport_included=True,transport_period=16,receiver_buffer_bytes=128,receiver_state_bytes=3,receiver_shadow_only=True,
        repeat_view_loader_included=True,repeat_view_caller_scratch_bytes=0,
        direct_repeat_decoder_included=True,repeat_shared_call_extra_stack_bytes=2,roots=(*base['roots'],*roots),compile_sources=sources,extra_flags=flags,
        relaxation=relaxation,
        source_time_and_work_callbacks_test_only=True,active_spi_overlap_implemented=False,
        full_game_sram_allocation_qualified=False,production_deadline_qualified=False,uart_audio_output_integrated=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'Partial native game/cache/repeat SPI raster link: {program}/61440 program bytes; {allocated}/4096 SRAM before final services/stack')
    assert report['passed']


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
