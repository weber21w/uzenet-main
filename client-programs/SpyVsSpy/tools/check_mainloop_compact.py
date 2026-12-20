#!/usr/bin/env python3
"""Original gameplay orchestration versus the shared native source ABI.

Retains the original main-loop vectors and oracle. Explicit test callbacks
still exclude production source timing, full NMI placement and presentation.
"""
import argparse
from pathlib import Path
import sys
from check_mainloop import SOURCES, FUNCTIONS, family
from mainloop_oracle import run
from mainloop_vectors import cases
from rom import ROOT, Rom, source_rom
from generate_compact_native import generate


def main(args):
    if args.py65_path:
        sys.path.insert(0, str(Path(args.py65_path).resolve()))
    rows = cases(Rom.read(source_rom()))
    if args.suite != 'all':
        rows = [r for r in rows if family(r) == args.suite]
    args.extra_waits = (0xdd7e,)
    name = 'mainloop-' + ('factored' if args.factored else 'compact')
    name += '' if args.suite == 'all' else '-' + args.suite
    sources = (*SOURCES, 'src/compact_source_abi.S')
    extra_paths = ('tools/check_mainloop_compact.py', 'tools/check_mainloop.py',
         'tools/mainloop_vectors.py', 'tools/ending_assets.py',
         'tools/time_expiry_oracle.py', 'tests/menu_call_fixture.S',
         'tests/ending_io_fixture.S', 'src/compact_source_abi.h')
    flags = ('-DSPY_WRAP_GFX=1', '-Wl,--wrap=spy_gfx_service_8f37',
             '-include', '../src/compact_source_abi.h')
    if args.factored:
        generated = []
        manifests = []
        for path in SOURCES:
            target, pointers, _ = generate(ROOT / path, args,
                [*flags, '-DSPY_BANKED_STATE=1', '-DSPY_SD_CONTEXT=spy_sd_context',
                 '-DSPY_SD_BUFFER=spy_sd_buffer', '-I../src', '-I../tests'],
                ROOT / 'data/tests' / name / 'native')
            generated.append(str(target.relative_to(ROOT)))
            manifests.append(str(target.with_suffix('.json').relative_to(ROOT)))
        sources = (*generated, 'src/compact_source_abi.S', 'src/compact_native_helpers.S',
                   str(pointers.relative_to(ROOT)))
        extra_paths += (*SOURCES, *manifests, 'tools/generate_compact_native.py')
        flags = ('-Wl,--relax,--wrap=spy_gfx_service_8f37',)
    run(args, name, sources, FUNCTIONS, rows, extra_paths, extra_flags=flags)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator', required=True)
    p.add_argument('--kernel', required=True)
    p.add_argument('--packrom', required=True)
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix', default='avr-')
    p.add_argument('--limit', type=int)
    p.add_argument('--match')
    p.add_argument('--factored', action='store_true')
    p.add_argument('--suite', choices=('all', 'begin', 'iteration', 'timeline', 'control'), default='all')
    main(p.parse_args())
