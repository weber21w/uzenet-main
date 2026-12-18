#!/usr/bin/env python3
"""Measure cached-PRG lookup data with the preceding resident game/MUX roots.

All code remains resident. This partial link retains trapping source services
and excludes production clock/input/audio/network integration. Never packaged.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from build_outlined import eligible
from generate_compact_native import generate as compact
from generate_rom_lookup_sources import generate as lookups
from hot_source_selection import fixed_source, flow_source
from native_hot_state import specialize
from native_outline_extended import outline
from rom import ROOT, source_rom, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    parent = ROOT/'data/tests/mux-game-budget/report.json'
    baseline = json.loads(parent.read_text()); assert baseline['passed']
    originals = list(baseline['candidate_objects']['factored-source'])
    assert all(h(p) == baseline['candidate_objects']['factored-source'][p] for p in originals)
    directory = ROOT/'data/tests/mux-game-lookups'; objdir = directory/'obj'
    objdir.mkdir(parents=True, exist_ok=True)
    lookup_sources, lookup_report = lookups(directory/'lookups')
    source_paths = {p: baseline['objects'][int(Path(p).name.split('-')[0])]['source']
        for p in originals if Path(p).name.split('-')[0].isdigit()}
    replaced = {}; compiled = []
    flags = [*baseline['compile_flags'], '-include', '../src/compact_source_abi.h']
    for before, source in source_paths.items():
        original = Path(source)
        if original not in lookup_sources: continue
        generated, _, record = compact(lookup_sources[original], args, flags, directory/'native')
        target = objdir/Path(before).name
        command = [args.avr_prefix+'gcc', '-mmcu=atmega644', '-Os', '-g',
            '-x', 'assembler-with-cpp', '-c', str(generated), '-o', str(target)]
        subprocess.run(command, cwd=ROOT/'default', check=True)
        replaced[before] = str(target)
        compiled.append(dict(source=source, source_sha256=h(source), object=str(target),
            object_sha256=h(target), preprocess=record, command=command))
    helper = objdir/'rom_lookups.o'
    command = [args.avr_prefix+'gcc', '-mmcu=atmega644', '-Os', '-g',
        '-x', 'assembler-with-cpp', '-c', str(ROOT/'src/rom_lookups.S'), '-o', str(helper)]
    subprocess.run(command, cwd=ROOT/'default', check=True)
    compiled.append(dict(source=str(ROOT/'src/rom_lookups.S'), source_sha256=h(ROOT/'src/rom_lookups.S'),
        object=str(helper), object_sha256=h(helper), command=command))
    paths = [replaced.get(p, p) for p in originals]+[str(helper)]
    roles = {replaced.get(p, p): s for p, s in source_paths.items()}
    selected = [p for p in paths if p in roles and eligible(roles[p])]
    fixed = [p for p in selected if fixed_source(roles[p])]
    flow = [p for p in paths if p in roles and flow_source(roles[p]) or
        Path(p).name in ('pointers-factored.o', 'compact-source-abi.o',
            'compact_native_helpers-factored.o', 'rom_lookups.o')]
    hot, hot_report = specialize(paths, selected, flow, directory/'hot', fixed_source=fixed)
    paired = dict(zip(paths, hot)); inputs = [paired[p] for p in selected]
    outputs, outline_report = outline(inputs, directory/'outlined')
    mapping = dict(zip(inputs, outputs)); linked = [mapping.get(p, p) for p in hot]
    prior_path = ROOT/'data/tests/mux-game-hot/report.json'; prior = json.loads(prior_path.read_text())
    assert len(prior['objects']) == len(originals)
    mapping = dict(zip(prior['objects'], linked[:-1])); elf = directory/'lookups.elf'
    command = [mapping.get(part, part) for part in prior['link_command']]
    command = [str(elf) if part == str(prior_path.parent/'hot.elf') else
        '-Wl,-Map='+str(elf.with_suffix('.map')) if part == '-Wl,-Map='+str(prior_path.parent/'hot.map')
        else part for part in command]
    command.insert(command.index('-o'), linked[-1])
    subprocess.run(command, cwd=ROOT/'default', check=True)
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix+'nm', '-n', str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    assert set(prior['roots']) <= set(symbols)
    assert symbols['__bss_end']&65535 == 0x3d8 and symbols['spy_oam']&65535 == 0x2d8
    assert symbols['mux_fg_cache']&65535 == 0x400 and symbols['mux_lut']&65535 == 0xb00
    sections = {p[0]: int(p[1]) for line in subprocess.check_output(
        [args.avr_prefix+'size', '-A', str(elf)], text=True).splitlines()
        if len(p := line.split()) == 3 and p[0].startswith('.')}
    size = sections.get('.text', 0)+sections.get('.data', 0)
    protected = {p: h(p) for p in originals if p not in source_paths or not eligible(source_paths[p])}
    assert all(p in linked for p in protected), 'Protected object changed'
    report = dict(passed=True, scope=__doc__, rom_sha256=h(source_rom()),
        baseline_report_sha256=h(parent), prior_hot_report_sha256=h(prior_path),
        program_bytes=size, prior_program_bytes=prior['program_bytes'],
        bytes_saved=prior['program_bytes']-size, program_limit=61440, program_fits=size <= 61440,
        bytes_over_limit=max(0, size-61440), roots=prior['roots'],
        duplicate_resident_data_bytes=lookup_report['duplicate_resident_data_bytes'],
        source_zp_address=0x2d8, hot_access_sites=len(hot_report['sites']),
        outlined_helpers=len(outline_report['helpers']), protected_objects=protected,
        original_objects={p: h(p) for p in paths}, compiled=compiled,
        objects={p: h(p) for p in linked}, link_command=command, elf_sha256=h(elf),
        tool_sha256=h(__file__), lookup_manifest_sha256=h(directory/'lookups/manifest.json'),
        hot_manifest_sha256=h(directory/'hot/manifest.json'),
        outline_manifest_sha256=h(directory/'outlined/manifest.json'),
        execution_verified=False, production_timing_verified=False,
        complete_game_fit_verified=False, packaged=False)
    write_if_changed(directory/'report.json', json.dumps(report, indent=2)+'\n')
    print(f'Cached PRG lookup integration: {size}/61440 bytes ({report["bytes_saved"]} saved); no package', flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--avr-prefix', default='avr-'); main(p.parse_args())
