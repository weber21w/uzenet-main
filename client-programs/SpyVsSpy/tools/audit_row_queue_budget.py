#!/usr/bin/env python3
"""Measure the row queue added to the preceding partial resident allocation.

All preceding game/audio/producer/compatibility roots remain. This is a cost
audit, not a completed raster integration or proof that the whole game fits.
An over-limit ELF is an intermediate only and is never packaged as a UZE.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from rom import ROOT, write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    baseline_path = ROOT/'data/tests/spi-pipeline-resident-budget/report.json'
    baseline = json.loads(baseline_path.read_text())
    assert baseline['passed'] and all(h(ROOT/p) == v for p,v in baseline['sources'].items())
    parent = baseline_path.parent/'spi-pipeline-resident-budget.elf'
    assert h(parent) == baseline['fixture_elf_sha256']
    relaxation = baseline['relaxation']
    for record in relaxation['objects']:
        assert h(record['source']) == record['source_sha256']
        assert h(record['object']) == record['object_sha256']
    assert h(relaxation['crt_fixed']) == relaxation['crt_fixed_sha256']
    directory = ROOT/'data/tests/row-queue-resident-budget'
    directory.mkdir(parents=True,exist_ok=True)
    allocation = directory/'state.S'
    write_if_changed(allocation, '#include "src/row_queue.h"\n.section .bss.spy_row_queue_state,"aw",@nobits\n'
                     '.global spy_row_queue_state\nspy_row_queue_state: .skip SPY_ROW_QUEUE_BYTES\n')
    objects = []
    records = []
    for path in (ROOT/'src/row_queue.S',ROOT/'src/row_queue_fill.S',allocation):
        target = directory/(path.stem+'.o')
        subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-g','-Wa,-mno-link-relax','-I'+str(ROOT),
                        '-x','assembler-with-cpp','-c',str(path),'-o',str(target)],check=True)
        records.append(dict(source=str(path),source_sha256=h(path),object=str(target),object_sha256=h(target)))
        objects.append(str(target))
    roots = ('spy_row_queue_init','spy_row_queue_begin','spy_row_queue_publish','spy_row_queue_take','spy_row_queue_fill','spy_row_queue_state')
    elf = directory/'row-queue-resident-budget.elf'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-nostartfiles','-Wl,--relax,--gc-sections,--undefined=__do_clear_bss',
                    *[v for v in baseline['extra_flags'] if v.startswith(('-Wl,','-T'))],
                    '-Wl,'+','.join('--undefined='+r for r in roots),relaxation['crt_fixed'],
                    *[record['object'] for record in relaxation['objects']],*objects,'-o',str(elf)],check=True)
    symbols = {p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines()
               if len(p:=line.split()) == 3}
    assert set((*baseline['roots'],*roots)) <= set(symbols)
    listing = subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True)
    sections = {p[0]:(int(p[1]),int(p[2])) for line in listing.splitlines()
                if len(p:=line.split()) == 3 and p[0].startswith('.')}
    program = sum(sections.get(s,(0,0))[0] for s in ('.text','.data'))
    ranges = {s:[start-0x800000,start-0x800000+size] for s,(size,start) in sections.items()
              if s in ('.data','.bss','.noinit') and size}
    ordered = sorted(ranges.values())
    assert all(0x100 <= s < e <= 0x1100 for s,e in ordered)
    assert all(l[1] <= r[0] for l,r in zip(ordered,ordered[1:]))
    allocated = sum(e-s for s,e in ordered)+sum(baseline['excluded_caller_buffers'].values())
    # No second set of slots: final integration can rearrange the existing two
    # 128-byte rows and 128-byte shadow destination into three contiguous slots.
    # This audit retains the old three receiver-state bytes as well as queue13.
    report = dict(passed=True,scope=__doc__,baseline_report_sha256=h(baseline_path),baseline_elf_sha256=h(parent),
                  sources={p:h(ROOT/p) for p in ('src/row_queue.S','src/row_queue.h','src/row_queue_fill.S','src/row_queue_fill.h','tools/audit_row_queue_budget.py')},
                  added_objects=records,fixture_elf_sha256=h(elf),program_bytes=program,
                  program_delta=program-baseline['fixture_program_bytes'],program_limit=61440,
                  program_fits=program <= 61440,program_over_limit=max(0,program-61440),
                  sram_sections=ranges,sram_bytes_before_final_services_and_stack=allocated,
                  sram_delta=allocated-baseline['diagnostic_and_caller_sram_bytes'],
                  sram_available_before_final_services_and_stack=4096-allocated,
                  queue_state_bytes=13,additional_packet_storage_bytes=0,existing_receiver_state_retained=True,
                  preceding_roots_retained=baseline['roots'],queue_roots=roots,packaged=False,
                  raster_queue_integrated=False,relaxed_gameplay_execution_qualified=False,
                  full_game_fit_qualified=False,production_deadline_qualified=False)
    # An explicit second cost candidate retains every game/audio root, while
    # retiring only the old version1 field producer/reader/view interfaces.
    # The v2 producer still calls the same source-derived sparse_line/encode;
    # native v2 metadata/palette/pipeline paths remain. This is not selected by
    # normal gameplay and does not claim execution of the relaxed code.
    obsolete = ('spy_sparse_frame','spy_sparse_prefetch_read','spy_sparse_packet_read',
                'spy_sparse_schedule_load','spy_sparse_view_load')
    flags = []
    for value in baseline['extra_flags']:
        if not value.startswith(('-Wl,','-T')):
            continue
        if value.startswith('-Wl,'):
            parts = [v for v in value.split(',')[1:] if v not in {'--undefined='+r for r in obsolete}]
            if not parts:
                continue
            value = '-Wl,'+','.join(parts)
        flags.append(value)
    modern = directory/'row-queue-v2-cost.elf'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-nostartfiles','-Wl,--relax,--gc-sections,--undefined=__do_clear_bss',
                    *flags,'-Wl,'+','.join('--undefined='+r for r in roots),relaxation['crt_fixed'],
                    *[record['object'] for record in relaxation['objects']],*objects,'-o',str(modern)],check=True)
    modern_symbols = {p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(modern)],text=True).splitlines()
                      if len(p:=line.split()) == 3}
    assert (set(baseline['roots'])-set(obsolete)) | set(roots) <= set(modern_symbols)
    assert not set(obsolete) & set(modern_symbols)
    modern_sections = {p[0]:int(p[1]) for line in subprocess.check_output([args.avr_prefix+'size','-A',str(modern)],text=True).splitlines()
                       if len(p:=line.split()) == 3 and p[0].startswith('.')}
    modern_program = modern_sections['.text']+modern_sections.get('.data',0)
    assert all(modern_sections[s] == sections[s][0] for s in ('.data','.bss','.noinit'))
    report['v2_only_cost_candidate'] = dict(elf_sha256=h(modern),removed_roots=obsolete,
        program_bytes=modern_program,program_recovered=program-modern_program,program_limit=61440,
        remaining_before_missing_code=61440-modern_program,program_fits=modern_program <= 61440,
        retained_game_audio_roots=True,old_format_retirement_not_selected_by_normal_build=True,
        packaged=False,execution_qualified=False,full_game_fit_qualified=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'Partial resident allocation with queue: {program}/61440 program bytes ({max(0,program-61440)} over); '
          f'{allocated}/4096 SRAM before final services/stack')
    print(f'Version2-only cost candidate: {modern_program}/61440 program bytes; '
          f'{program-modern_program} recovered by omitting five obsolete format roots')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
