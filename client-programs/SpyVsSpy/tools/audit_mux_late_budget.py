#!/usr/bin/env python3
"""Measure second native outlining in the partial resident game/MUX link.

Production clock/input/work services still trap. No game package is produced;
the application margin does not establish complete-game fit or live timing.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from native_outline_late import outline
from verify_native_outline_late import verify
from rom import ROOT, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    parent = ROOT/'data/tests/mux-game-short/report.json'; prior = json.loads(parent.read_text())
    assert prior['passed']
    paths = list(prior['objects']); assert all(h(p) == prior['objects'][p] for p in paths)
    branches = json.loads((parent.parent/'branches/manifest.json').read_text())
    selected = [r['output'] for r in branches['objects'] if r['source'] in branches['selected']]
    assert set(selected) <= set(paths)
    directory = ROOT/'data/tests/mux-game-late'
    outlined, report = outline(selected, directory/'late'); verification = verify(directory/'late/manifest.json')
    mapping = dict(zip(selected, outlined)); outputs = [mapping.get(p, p) for p in paths]
    mapping = dict(zip(paths, outputs)); elf = directory/'late.elf'
    command = [mapping.get(p, p) for p in prior['link_command']]
    command = [str(elf) if p == str(parent.parent/'short.elf') else
        '-Wl,-Map='+str(elf.with_suffix('.map')) if p == '-Wl,-Map='+str(parent.parent/'short.map') else p for p in command]
    subprocess.run(command, cwd=ROOT/'default', check=True)
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix+'nm', '-n', str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    assert set(prior['roots']) <= set(symbols)
    assert symbols['__bss_end']&65535 == 0x3d8 and symbols['spy_oam']&65535 == 0x2d8
    assert symbols['mux_fg_cache']&65535 == 0x400 and symbols['mux_lut']&65535 == 0xb00
    assert all(p in outputs and h(p) == digest for p, digest in prior['protected_objects'].items())
    sections = {p[0]: int(p[1]) for line in subprocess.check_output(
        [args.avr_prefix+'size', '-A', str(elf)], text=True).splitlines()
        if len(p := line.split()) == 3 and p[0].startswith('.')}
    size = sections.get('.text', 0)+sections.get('.data', 0)
    report = dict(passed=True, scope=__doc__, tool_sha256=h(__file__), parent_report_sha256=h(parent),
        program_bytes=size, program_limit=61440, prior_program_bytes=prior['program_bytes'],
        bytes_saved=prior['program_bytes']-size, program_fits=size <= 61440,
        roots=prior['roots'], protected_objects=prior['protected_objects'],
        helpers=verification['helpers'], sites=verification['sites'],
        late_manifest_sha256=h(directory/'late/manifest.json'), late_verification_sha256=h(directory/'late/verification.json'),
        objects={p: h(p) for p in outputs}, link_command=command, elf_sha256=h(elf),
        execution_verified=False, production_timing_verified=False, complete_game_fit_verified=False, packaged=False)
    write_if_changed(directory/'report.json', json.dumps(report, indent=2)+'\n')
    print(f'Second native outlining integration: {size}/61440 bytes ({report["bytes_saved"]} saved); no package', flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('--avr-prefix', default='avr-'); main(p.parse_args())
