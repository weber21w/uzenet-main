#!/usr/bin/env python3
"""Original full game orchestration versus native cached-PRG AVR assembly.

Uses the unchanged original vectors/oracle, with the existing explicit
test-only video/input/work/device callbacks. No source frame timing is added.
"""
import argparse
from pathlib import Path
import sys
import mainloop_oracle
from build_small import build
from frozen_small_fixture import frozen_build
from mainloop_small_vectors import load as vectors,encoded
from hashlib import sha256
import json
from check_mainloop import SOURCES, FUNCTIONS
from mainloop_vectors import cases
from rom import ROOT, Rom, source_rom


def main(args):
    if args.py65_path: sys.path.insert(0, str(Path(args.py65_path).resolve()))
    name = 'mainloop-small'
    roots = '-Wl,' + ','.join('--undefined=' + f[1] for f in FUNCTIONS)
    flags = ('-DSPY_BANKED_STATE=1', roots, '-DSPY_WRAP_GFX=1', '-Wl,--wrap=spy_gfx_service_8f37')
    sources = (*SOURCES, str(Path(args.kernel).resolve()/'spiram.s'))
    assert args.start>=0 and (args.stop is None or args.stop>args.start)
    assert not args.limit and not args.match, 'Use --start/--stop for bounded validation'
    directory=ROOT/'data/tests'/name
    elf, symbols = frozen_build(args, name, sources, flags)
    inputs=vectors(directory);end=args.stop if args.stop is not None else len(inputs)
    assert 0<=args.start<end<=len(inputs)
    selected=inputs[args.start:end]
    destination=directory/'parts'/f'{args.start:04d}-{end:04d}.json'
    if args.resume and destination.exists():
        r=json.loads(destination.read_text())
        if (r.get('passed') and r.get('fixture_elf_sha256')==sha256(elf.read_bytes()).hexdigest() and
            r.get('range_start')==args.start and r.get('range_end')==end and
            all((ROOT/p).is_file() and sha256((ROOT/p).read_bytes()).hexdigest()==v for p,v in r['sources'].items())):
            print(f'PASS: reused guarded mainloop range {args.start}..{end-1}',flush=True);return
    # The existing oracle owns all reference execution, comparisons and guards.
    # Supply the explicitly prebuilt fixture instead of recompiling its .S.
    def prebuilt(options, requested_name, requested_sources, requested_flags):
        assert options is args and requested_name == name
        assert tuple(requested_sources) == sources
        assert tuple(requested_flags) == flags
        return elf, symbols
    previous = mainloop_oracle.build
    mainloop_oracle.build = prebuilt
    try:
        args.extra_waits = (0xdd7e,)
        generated = tuple(str(p.relative_to(ROOT)) for p in (directory/'native').glob('*') if p.suffix in ('.S','.json'))
        mainloop_oracle.run(args, name, SOURCES, FUNCTIONS, selected,
            ('tools/check_mainloop_small.py', 'tools/build_outlined.py', 'tools/native_outline.py', 'tools/build_lookup.py','tools/build_short.py','tools/build_late.py','tools/build_small.py','tools/native_outline_small.py','tools/verify_native_outline_small.py','tools/native_outline_late.py','tools/verify_native_outline_late.py','tools/native_short_branches.py','tools/generate_rom_lookup_sources.py','src/rom_lookups.S','src/rom_lookups.h',
             'tools/native_hot_state.py','tools/native_edits.py','tools/native_outline_extended.py','tools/hot_source_selection.py',
             'tools/generate_compact_native.py', 'tools/check_mainloop.py', 'tools/mainloop_vectors.py',
             'tools/ending_assets.py', 'tools/time_expiry_oracle.py', 'tests/menu_call_fixture.S',
             'tests/ending_io_fixture.S', 'src/compact_source_abi.S', 'src/compact_source_abi.h',
             'src/compact_native_helpers.S', str((directory/'base-build.json').relative_to(ROOT)),str((directory/'branches/manifest.json').relative_to(ROOT)),str((directory/'short-build.json').relative_to(ROOT)),str((directory/'late/manifest.json').relative_to(ROOT)),str((directory/'late-build.json').relative_to(ROOT)),str((directory/'small/manifest.json').relative_to(ROOT)),str((directory/'build.json').relative_to(ROOT)),
             str((directory/'outlined/manifest.json').relative_to(ROOT)),
             str((directory/'hot/manifest.json').relative_to(ROOT)),str((directory/'lookups/manifest.json').relative_to(ROOT)), *generated,'tools/frozen_small_fixture.py','tools/mainloop_small_vectors.py',
             str((directory/'frozen/manifest.json').relative_to(ROOT)),str((directory/'vectors.json').relative_to(ROOT)),str((directory/'vectors-data.json').relative_to(ROOT))),
            extra_flags=('-DSPY_WRAP_GFX=1', '-Wl,--wrap=spy_gfx_service_8f37'))
        report=json.loads((elf.parent/'report.json').read_text())
        assert report['cases']==len(selected) and report['vectors_sha256']==sha256(encoded(selected)).hexdigest()
        report.update(range_start=args.start,range_end=end,total_cases=len(inputs),guarded_independent_batch=True)
        from rom import write_if_changed
        write_if_changed(destination,json.dumps(report,indent=2)+'\n')
    finally:
        mainloop_oracle.build = previous


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator', 'kernel', 'packrom'): p.add_argument('--'+name, required=True)
    p.add_argument('--py65-path'); p.add_argument('--avr-prefix', default='avr-')
    p.add_argument('--limit', type=int); p.add_argument('--match')
    p.add_argument('--start',type=int,default=0);p.add_argument('--stop',type=int);p.add_argument('--resume',action='store_true')
    main(p.parse_args())
