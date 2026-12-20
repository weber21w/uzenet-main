#!/usr/bin/env python3
"""Original full game orchestration versus native cached-PRG AVR assembly.

Uses the unchanged original vectors/oracle, with the existing explicit
test-only video/input/work/device callbacks. No source frame timing is added.
"""
import argparse
from pathlib import Path
import sys
import mainloop_oracle
from build_late import build
from check_mainloop import SOURCES, FUNCTIONS
from mainloop_vectors import cases
from rom import ROOT, Rom, source_rom


def main(args):
    if args.py65_path: sys.path.insert(0, str(Path(args.py65_path).resolve()))
    name = 'mainloop-late'
    roots = '-Wl,' + ','.join('--undefined=' + f[1] for f in FUNCTIONS)
    flags = ('-DSPY_BANKED_STATE=1', roots, '-DSPY_WRAP_GFX=1', '-Wl,--wrap=spy_gfx_service_8f37')
    sources = (*SOURCES, str(Path(args.kernel).resolve()/'spiram.s'))
    elf, symbols = build(args, name, sources, flags)
    directory = elf.parent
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
        mainloop_oracle.run(args, name, SOURCES, FUNCTIONS, cases(Rom.read(source_rom())),
            ('tools/check_mainloop_late.py', 'tools/build_outlined.py', 'tools/native_outline.py', 'tools/build_lookup.py','tools/build_short.py','tools/build_late.py','tools/native_outline_late.py','tools/verify_native_outline_late.py','tools/native_short_branches.py','tools/generate_rom_lookup_sources.py','src/rom_lookups.S','src/rom_lookups.h',
             'tools/native_hot_state.py','tools/native_edits.py','tools/native_outline_extended.py','tools/hot_source_selection.py',
             'tools/generate_compact_native.py', 'tools/check_mainloop.py', 'tools/mainloop_vectors.py',
             'tools/ending_assets.py', 'tools/time_expiry_oracle.py', 'tests/menu_call_fixture.S',
             'tests/ending_io_fixture.S', 'src/compact_source_abi.S', 'src/compact_source_abi.h',
             'src/compact_native_helpers.S', str((directory/'base-build.json').relative_to(ROOT)),str((directory/'branches/manifest.json').relative_to(ROOT)),str((directory/'short-build.json').relative_to(ROOT)),str((directory/'late/manifest.json').relative_to(ROOT)),str((directory/'build.json').relative_to(ROOT)),
             str((directory/'outlined/manifest.json').relative_to(ROOT)),
             str((directory/'hot/manifest.json').relative_to(ROOT)),str((directory/'lookups/manifest.json').relative_to(ROOT)), *generated),
            extra_flags=('-DSPY_WRAP_GFX=1', '-Wl,--wrap=spy_gfx_service_8f37'))
    finally:
        mainloop_oracle.build = previous


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator', 'kernel', 'packrom'): p.add_argument('--'+name, required=True)
    p.add_argument('--py65-path'); p.add_argument('--avr-prefix', default='avr-')
    p.add_argument('--limit', type=int); p.add_argument('--match')
    main(p.parse_args())
