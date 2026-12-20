#!/usr/bin/env python3
"""Original clock/animation/boundary and room initialization versus cached PRG.

Uses the existing original-execution setup oracle and explicit video-only wait
callbacks. Neither raster deadlines nor gameplay source timing are supplied.
"""
import argparse
from pathlib import Path
import random
import sys
import setup_oracle
from build_short import build
from check_setup import SOURCES, FUNCTIONS as SETUP
from rom import ROOT, Rom, source_rom
from setup_vectors import cases as setup_cases

FUNCTIONS = ((0x82e7, 'spy_clock_hud_init_82e7', None),
    (0x89b9, 'spy_animation_89b9', None), (0xda55, 'spy_boundary_da55', None), SETUP[19])


def cases(rom):
    rng = random.Random(0x89148331); rows = []
    def add(label, kind, patch):
        state = bytearray(rng.randbytes(2048))
        for p, v in {0: 0x88, 1: 0x1e, 7: 0, 0x81: 0, 0x7b: 0,
                0x1d: 0x80, 0x3d: 0x80, 0x27: 0, 0x47: 0, **patch}.items(): state[p] = v
        palette = bytearray(v&63 for v in rng.randbytes(32))
        for p in (0, 4, 8, 12): palette[p+16] = palette[p]
        video = rng.randbytes(2048)+palette+bytes([0x1e, 0, 0, 0])
        rows.append((label, kind, 0, 0, bytes(state), video, bytes(3)))
    for mode in (0, 1, 2, 255):
        for level in range(256): add(f'clock-{mode}-{level}', 0, {0x7af: mode, 0x5d: level})
    for direction in range(256):
        for phase in (0, 7, 8, 15):
            add(f'animation-{direction}-{phase}', 1,
                {0x25: direction, 0x45: direction^255, 0x2d: phase, 0x4d: 15-phase})
    for x in range(256):
        for y in (0, 128, 255):
            add(f'boundary-{x}-{y}', 2, {0x1e: x, 0x1f: y, 0x3e: y, 0x3f: x})
    for label, kind, actor, arg, state, video, pads in setup_cases(rom):
        if label.startswith('full-init-'): rows.append((label, 3, actor, arg, state, video, pads))
    return rows


def main(args):
    if args.py65_path: sys.path.insert(0, str(Path(args.py65_path).resolve()))
    name = 'lookup-table-calls'; inputs = cases(Rom.read(source_rom()))
    roots = '-Wl,'+','.join('--undefined='+f[1] for f in FUNCTIONS)
    sources = (*SOURCES, str(Path(args.kernel).resolve()/'spiram.s'))
    flags = ('-DSPY_BANKED_STATE=1', roots)
    elf, symbols = build(args, name, sources, flags); directory = elf.parent
    def prebuilt(options, requested_name, requested_sources, requested_flags):
        assert options is args and requested_name == name and tuple(requested_sources) == sources
        assert tuple(requested_flags) == flags
        return elf, symbols
    previous = setup_oracle.build; setup_oracle.build = prebuilt
    try:
        paths = ('tools/check_lookup_tables.py', 'tools/setup_vectors.py', 'tools/room_assets.py',
            'tools/build_short.py', 'tools/build_lookup.py', 'tools/generate_rom_lookup_sources.py',
            'tools/generate_compact_native.py', 'tools/hot_source_selection.py', 'tools/native_hot_state.py',
            'tools/native_edits.py', 'tools/native_outline.py', 'tools/native_outline_extended.py',
            'tools/native_short_branches.py', 'src/rom_lookups.S', 'src/rom_lookups.h',
            *(str(p.relative_to(ROOT)) for p in directory.rglob('*') if p.is_file() and
                (p.suffix == '.json' and p.name not in ('report.json', 'quick-report.json') or
                 p.suffix == '.S' and p.parent.name in ('native', 'lookups'))))
        setup_oracle.run(args, name, SOURCES, FUNCTIONS, inputs, paths)
    finally: setup_oracle.build = previous


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator', 'kernel', 'packrom'): p.add_argument('--'+name, required=True)
    p.add_argument('--py65-path'); p.add_argument('--avr-prefix', default='avr-')
    p.add_argument('--limit', type=int); p.add_argument('--match'); main(p.parse_args())
