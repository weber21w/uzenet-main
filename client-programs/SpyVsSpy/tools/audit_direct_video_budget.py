#!/usr/bin/env python3
"""Size direct background/palette scanout with all preceding native game roots.

Only the superseded packet-field renderer/producer/queue roots are removed.
The raw compositor/encoder and all game/audio roots, including $856F, remain.
One composed FG row is allocated; full-field FG cache/production, source-time
scheduling, UART/network and final stack/services remain missing.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from build_packed_budget import build
from generate_direct_field_scanline import generate
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    base_path = ROOT/'data/tests/queue-video-resident-budget/report.json'
    base = json.loads(base_path.read_text())
    assert base['passed'] and all(h(ROOT/p) == v for p,v in base['sources'].items())
    retained = base['candidates'][0]
    for record in retained['relaxation']['objects']:
        assert h(record['source']) == record['source_sha256'] and h(record['object']) == record['object_sha256']
    removed = {
        'spy_video_queue','spy_packed_hsync','spy_packed_prefix','spy_packed_draw_line','spy_pair_video_prime',
        'spy_sparse_frame','spy_sparse_repeat','spy_sparse_repeat_frame','spy_repeat_packet_read',
        'spy_sparse_prefetch_read','spy_sparse_packet_read','spy_sparse_schedule_load',
        'spy_sparse_view_load','spy_sparse_view_palette','spy_sparse_palette_cache','spy_resident_view_cache',
        'spy_row_queue_init','spy_row_queue_begin','spy_row_queue_fill','spy_row_queue_publish','spy_row_queue_take',
        'spy_spi_pipeline_read','spy_spi_pipeline_packet','spy_repeat_view_load'}
    added = {'spy_video_direct','spy_direct_hsync','spy_direct_prefix','spy_direct_draw_line',
             'spy_direct_palette_finish','spy_direct_split','spy_packed_source','direct_lut'}
    roots = (set(retained['roots'])-removed)|added
    assert {'spy_sparse_line','spy_sparse_encode','spy_sparse_palette','spy_inventory_discard_both_856f'} <= roots
    directory = ROOT/'data/tests/direct-video-resident-budget'
    directory.mkdir(parents=True,exist_ok=True)
    script = directory/'link.ld'
    write_if_changed(script,(ROOT/'data/tests/queue-video-resident-budget/link.ld').read_text())
    write_if_changed(ROOT/'data/sparse/direct-field-scanline.inc',generate())
    sources = tuple(r['source'] for r in retained['relaxation']['objects'])+('src/direct_split.S',)
    flags = list(retained['relaxation']['compile_flags'])+retained['relaxation']['link_flags'][1:]
    updated = []
    for flag in flags:
        flag = flag.replace('../src/queue_video_config.h','../src/direct_video_config.h')
        flag = flag.replace(str(ROOT/'data/tests/queue-video-resident-budget/link.ld'),str(script))
        if flag.startswith('-Wl,'):
            parts = [p for p in flag.split(',')[1:] if p not in {'--undefined='+r for r in removed}]
            if not parts:
                continue
            flag = '-Wl,'+','.join(parts)
        updated.append(flag)
    updated.append('-Wl,'+','.join('--undefined='+r for r in sorted(added)))
    elf,syms,protection = build(args,'direct-video-resident-budget',sources,updated,package=False)
    assert roots <= set(syms)
    assert not (removed & set(syms)), ('Superseded entry retained',removed & set(syms))
    assert syms['spy_packed_source'] == 0x800100 and syms['direct_lut'] == 0x800900
    assert syms['spy_packed_palrow'] == syms['direct_workspace']+278
    assert syms['spy_packed_audio'] == syms['spy_packed_palrow']+256
    assert syms['spy_direct_mask'] == syms['direct_workspace']+128
    rows = subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True).splitlines()
    sections = {p[0]:(int(p[1]),int(p[2])) for line in rows if len(p:=line.split()) == 3 and p[0].startswith('.')}
    program = sum(sections.get(s,(0,0))[0] for s in ('.text','.data'))
    ranges = {s:[start-0x800000,start-0x800000+size] for s,(size,start) in sections.items() if s in ('.data','.bss','.noinit') and size}
    ordered = sorted(ranges.values())
    assert all(0x100 <= s < e <= 0x1100 for s,e in ordered)
    assert all(a[1] <= b[0] for a,b in zip(ordered,ordered[1:]))
    allocated = sum(e-s for s,e in ordered)+sum(base['excluded_caller_buffers'].values())
    paths = (*sources,'tools/audit_direct_video_budget.py','tools/build_packed_budget.py',
        'src/direct_video_config.h','src/sparse_config.h','src/apu_inline.h',
        'videoModeSpyDirect/scanout.S','videoModeSpyDirect/videoMode.def.h','videoModeSpyDirect/videoMode.h',
        'tools/generate_direct_field_scanline.py','tools/generate_direct_scanline.py',
        'tools/generate_repeat_scanline.py','tools/generate_packed_scanline.py','tools/generate_sparse_scanline.py',
        'data/sparse/direct-field-scanline.inc',str(script.relative_to(ROOT)))
    report = dict(passed=True,scope=__doc__,sources={p:h(ROOT/p) for p in paths},
        baseline_report_sha256=h(base_path),fixture_elf_sha256=h(elf),program_bytes=program,program_limit=61440,
        program_fits=program <= 61440,remaining_before_missing_code=61440-program,
        sram_sections=ranges,excluded_caller_buffers=base['excluded_caller_buffers'],
        counted_sram_before_services_and_stack=allocated,remaining_before_services_and_stack=4096-allocated,
        roots=sorted(roots),removed_roots=sorted(set(retained['roots']) & removed),relaxation=protection,
        composed_foreground_row_bytes=128,shared_producer_workspace_bytes=278,palette_band_table_bytes=256,
        reused_inline_mixer_bytes=24,compile_sources=sources,extra_flags=updated,packaged=False,
        full_field_foreground_cache_implemented=False,production_background_field_producer_implemented=False,
        production_deadline_qualified=False,full_game_fit_qualified=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'Partial direct BG/palette/game link: {program}/61440 program bytes; {allocated}/4096 SRAM before missing cache/services/stack',flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
