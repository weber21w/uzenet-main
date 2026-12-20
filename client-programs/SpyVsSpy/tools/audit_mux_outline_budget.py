#!/usr/bin/env python3
"""Size the current MUX integration roots after native straight-line outlining.

This partial link retains all baseline roots and untouched timed objects.
Unbound production services still trap. It is never packaged or executed;
matching a flash limit alone would not qualify gameplay or the final fit.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from native_outline import outline
from build_outlined import eligible as eligible_source
from rom import ROOT, source_rom, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    parent = ROOT / 'data/tests/mux-game-budget/report.json'
    baseline = json.loads(parent.read_text())
    assert baseline['passed']
    for path, digest in baseline['sources'].items(): assert h(path) == digest, path
    originals = list(baseline['candidate_objects']['factored-source'])
    for path in originals:
        assert h(path) == baseline['candidate_objects']['factored-source'][path], path
    eligible = [path for path in originals if Path(path).name.split('-', 1)[0].isdigit()
                and path.endswith('-factored.o') and eligible_source(
                    baseline['objects'][int(Path(path).name.split('-', 1)[0])]['source'])]
    directory = ROOT / 'data/tests/mux-game-outlined'
    outputs, manifest = outline(eligible, directory / 'obj')
    replacements = dict(zip(eligible, outputs))
    selected = [replacements.get(p, p) for p in originals]
    elf = directory / 'outlined.elf'
    script = parent.parent / 'link.ld'
    crt = parent.parent / 'obj/crt-fixed.o'
    command = [args.avr_prefix + 'gcc', '-mmcu=atmega644', '-nostartfiles',
        '-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800400',
        '-Wl,--wrap=spy_gfx_service_8f37,--wrap=SpiRamReadU8,--relax',
        '-Wl,-Map=' + str(elf.with_suffix('.map')),
        '-Wl,' + ','.join('--undefined=' + r for r in baseline['roots']),
        '-T' + str(script), str(crt), *selected, '-o', str(elf)]
    subprocess.run(command, cwd=ROOT / 'default', check=True)
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix + 'nm', '-n', str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    assert set(baseline['roots']) <= set(symbols)
    sections = {p[0]: int(p[1]) for line in subprocess.check_output(
        [args.avr_prefix + 'size', '-A', str(elf)], text=True).splitlines()
        if len(p := line.split()) == 3 and p[0].startswith('.')}
    size = sections.get('.text', 0) + sections.get('.data', 0)
    original_size = next(r['program_bytes'] for r in baseline['candidates'] if r['name'] == 'factored-source')
    assert symbols['__bss_end'] & 65535 == 0x3d8
    assert symbols['mux_fg_cache'] & 65535 == 0x400 and symbols['mux_lut'] & 65535 == 0xb00
    report = dict(passed=True, scope=__doc__, rom_sha256=h(source_rom()),
        baseline_report_sha256=h(parent), baseline_program_bytes=original_size,
        program_bytes=size, program_limit=61440, program_fits=size <= 61440,
        bytes_over_limit=max(0, size-61440), saved_program_bytes=original_size-size,
        roots=baseline['roots'], protected_objects={p: h(p) for p in originals if p not in replacements},
        objects={p: h(p) for p in selected}, elf_sha256=h(elf), link_command=command,
        outlining_manifest_sha256=h(directory / 'obj/manifest.json'),
        outlined_helpers=len(manifest['helpers']),
        tool_sha256=h(Path(__file__)), outliner_sha256=h(ROOT / 'tools/native_outline.py'),
        added_call_stack_bytes=2, execution_verified=False, production_timing_verified=False,
        complete_game_fit_verified=False, packaged=False)
    write_if_changed(directory / 'report.json', json.dumps(report, indent=2) + '\n')
    print(f'Outlined native integration: {size}/61440 bytes, saves {original_size-size}; no package', flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--avr-prefix', default='avr-')
    main(p.parse_args())
