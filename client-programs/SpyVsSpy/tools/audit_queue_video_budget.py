#!/usr/bin/env python3
"""Size the actual contiguous queue raster with all preceding game/audio roots.

The retained and version2-only configurations are partial cost links. Neither
is a completed game allocation. Over-limit/intermediate ELFs are not packaged.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from build_packed_budget import build
from generate_queue_scanline import generate
from rom import ROOT,write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    path = ROOT/'data/tests/spi-pipeline-resident-budget/report.json'
    base = json.loads(path.read_text())
    assert base['passed'] and all(h(ROOT/p) == v for p,v in base['sources'].items())
    parent_elf = path.parent/'spi-pipeline-resident-budget.elf'
    assert h(parent_elf) == base['fixture_elf_sha256']
    kernel = Path(args.kernel).resolve()
    assert h(kernel/'spiram.s') == h(next(r['source'] for r in base['relaxation']['objects'] if Path(r['source']).name == 'spiram.s'))
    write_if_changed(ROOT/'data/sparse/queue-scanline.inc',generate())
    directory = ROOT/'data/tests/queue-video-resident-budget'
    directory.mkdir(parents=True,exist_ok=True)
    script = directory/'link.ld'
    write_if_changed(script,(path.parent/'link.ld').read_text())
    cache = directory/'cache.S'
    write_if_changed(cache,'.section .bss.spy_view_cache,"aw",@nobits\n.global spy_resident_view_cache\nspy_resident_view_cache: .skip 96\n')
    sources = tuple(str(cache.relative_to(ROOT)) if p == 'data/tests/spi-pipeline-resident-budget/cache.S' else p for p in base['compile_sources'])
    sources += ('src/row_queue.S','src/row_queue_fill.S','src/inventory_all.S')
    roots = tuple('spy_video_queue' if r == 'spy_video_repeat_rx' else r for r in base['roots'])
    added_roots = ('spy_row_queue_init','spy_row_queue_begin','spy_row_queue_fill','spy_row_queue_publish','spy_row_queue_take','spy_inventory_discard_both_856f')
    roots += added_roots
    flags = tuple(v.replace('../src/repeat_rx_video_config.h','../src/queue_video_config.h')
                  .replace(str(path.parent/'link.ld'),str(script)).replace('spy_video_repeat_rx','spy_video_queue') for v in base['extra_flags'])
    flags += ('-Wl,'+','.join('--undefined='+r for r in added_roots),)
    removed = ('spy_sparse_frame','spy_sparse_prefetch_read','spy_sparse_packet_read','spy_sparse_schedule_load','spy_sparse_view_load')
    reports = []
    for version2 in (False,True):
        name = 'queue-video-v2-cost' if version2 else 'queue-video-resident-budget'
        candidate_flags = []
        for value in flags:
            if version2 and value.startswith('-Wl,'):
                parts = [p for p in value.split(',')[1:] if p not in {'--undefined='+r for r in removed}]
                if not parts:
                    continue
                value = '-Wl,'+','.join(parts)
            candidate_flags.append(value)
        elf,symbols,protection = build(args,name,sources,candidate_flags,package=False)
        expected = set(roots)-(set(removed) if version2 else set())
        assert expected <= set(symbols)
        if version2:
            assert not set(removed) & set(symbols)
        assert symbols['spy_packed_source'] == 0x800100 and symbols['spy_packed_lut'] == 0x800900
        assert symbols['spy_pair_row2']-symbols['spy_pair_row0'] == 256
        assert symbols['spy_packed_palrow']-symbols['spy_packed_rows'] == 384
        assert symbols['spy_packed_audio']-symbols['spy_packed_rows'] == 406
        assert symbols['spy_repeat_rx_pointer'] == symbols['spy_row_queue_state']+10
        listing = subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True)
        sections = {p[0]:(int(p[1]),int(p[2])) for line in listing.splitlines() if len(p:=line.split()) == 3 and p[0].startswith('.')}
        program = sum(sections.get(s,(0,0))[0] for s in ('.text','.data'))
        ranges = {s:[start-0x800000,start-0x800000+size] for s,(size,start) in sections.items() if s in ('.data','.bss','.noinit') and size}
        ordered = sorted(ranges.values())
        assert all(0x100 <= s < e <= 0x1100 for s,e in ordered)
        assert all(l[1] <= r[0] for l,r in zip(ordered,ordered[1:]))
        allocated = sum(e-s for s,e in ordered)+sum(base['excluded_caller_buffers'].values())
        reports.append(dict(name=name,elf_sha256=h(elf),program_bytes=program,program_limit=61440,
            program_fits=program <= 61440,remaining_before_missing_code=61440-program,sram_sections=ranges,
            counted_sram_before_services_and_stack=allocated,remaining_before_services_and_stack=4096-allocated,
            roots=sorted(expected),removed_roots=removed if version2 else [],relaxation=protection,packaged=False))
        print(f'Queue raster {name}: {program}/61440 program bytes; {allocated}/4096 SRAM before final services/stack',flush=True)
    paths = (*sources,'src/queue_video_config.h','src/row_queue.h','src/row_queue_fill.h','src/row_queue_raster.inc','src/row_queue_arm.inc',
        'videoModeSpyQueue/scanout.S','videoModeSpyQueue/videoMode.def.h','videoModeSpyQueue/videoMode.h',
        'tools/audit_queue_video_budget.py','tools/build_packed_budget.py','tools/generate_queue_scanline.py',
        'tools/generate_repeat_rx_scanline.py','tools/generate_repeat_scanline.py','tools/generate_packed_scanline.py',
        'tools/generate_sparse_scanline.py','data/sparse/queue-scanline.inc',str(script.relative_to(ROOT)))
    hashes = dict(base['sources'])
    hashes.update({p:h(ROOT/p) for p in paths})
    report = dict(passed=True,scope=__doc__,sources=hashes,baseline_report_sha256=h(path),baseline_elf_sha256=h(parent_elf),
        candidates=reports,preceding_roots=base['roots'],excluded_caller_buffers=base['excluded_caller_buffers'],
        packet_storage_bytes=384,producer_workspace_alias_bytes=278,queue_state_bytes=13,reused_mixer_bytes=24,
        queue_storage_rearranged=True,queue_receive_state_aliases_context=True,old_extra_receiver_state_removed=True,
        active_packet_publication_implemented=True,active_prefix_arming_implemented=True,stream_count_bytes=1,
        new_original_entry='856F',new_original_entry_source='src/inventory_all.S',
        full_game_fit_qualified=False,production_deadline_qualified=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
