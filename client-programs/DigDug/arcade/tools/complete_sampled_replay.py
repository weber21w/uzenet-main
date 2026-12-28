#!/usr/bin/env python3
"""Verify a separate first-sample INP against two fresh native MAME playbacks.

A failed comparison trace supplies input grouping only. No captured port state
is used to generate the expected arcade state. Originals are never modified.
"""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import zlib
from capture_mame_inp import FRAME, decode
from replay_mame_cuzebox import verify_equivalent_inputs

ROOT = Path(__file__).resolve().parents[2]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def input_ledger(original, derived):
    """Compare complete INPs, allowing only the two specified P1 bit fields."""
    before, after = original.read_bytes(), derived.read_bytes()
    assert before[:64] == after[:64], 'Original INP header changed'
    source = list(FRAME.iter_unpack(zlib.decompress(before[64:])))
    target = list(FRAME.iter_unpack(zlib.decompress(after[64:])))
    assert len(source) == len(target), 'Input frame count changed'
    edits = []
    for frame, (old, new) in enumerate(zip(source, target)):
        for column, (a, b) in enumerate(zip(old, new)):
            mask = 15 if column == 8 else 1 if column == 10 else 0
            assert not (a ^ b) & ~mask, f'Non-P1 input or timestamp changed at {frame}'
            if a != b:
                edits.append(dict(input_frame=frame, field='P1 directions' if column == 8 else 'P1 pump',
                                  original=a, derived=b))
    return dict(original_sha256=sha(original), derived_sha256=sha(derived),
                header_preserved=True, timestamps_and_other_ports_preserved=True,
                frames=len(source), edited_values=edits)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--movie', type=Path, required=True, help='Input movie consumed by the actual captured port run')
    p.add_argument('--trace', type=Path, required=True)
    p.add_argument('--original', type=Path, default=ROOT/'assets/digdug-test.inp')
    p.add_argument('--output-dir', type=Path, required=True, help='New, unused directory')
    p.add_argument('--elf', type=Path, default=ROOT/'default/DIGDUG-ARCADE-128K.elf')
    p.add_argument('--emulator', type=Path, default=Path('/home/datastream/dev/cuzebox-ex/cuzebox'))
    p.add_argument('--mame', type=Path, default=Path('/usr/games/mame'))
    p.add_argument('--debugger', type=Path)
    p.add_argument('--timeout', type=int, default=120)
    a = p.parse_args()
    for field in ('movie', 'trace', 'original', 'output_dir', 'elf', 'emulator', 'mame'):
        setattr(a, field, getattr(a, field).resolve())
    assert a.timeout > 0
    source_hash, original_hash = sha(a.movie), sha(a.original)
    trace = json.loads(gzip.decompress(a.trace.read_bytes()))
    captured = trace['result']
    assert captured['source_sha256'] == source_hash
    assert captured['elf_sha256'] == sha(a.elf), 'Trace belongs to another executable'
    assert captured['emulator_sha256'] == sha(a.emulator), 'Trace belongs to another emulator'
    assert captured['native_ticks'] > 0 and trace['rows']
    a.output_dir.mkdir(parents=True, exist_ok=False)
    out = a.output_dir
    stages = []
    result = dict(passed=False, full_original_movie_parity_verified=False,
                  original_sha256=original_hash, captured_input_sha256=source_hash,
                  captured_trace_sha256=sha(a.trace), elf_sha256=sha(a.elf),
                  emulator_sha256=sha(a.emulator), captured_run_passed=captured['passed'],
                  captured_first_mismatch=captured.get('first_mismatch'), stages=stages)

    def run(name, arguments):
        print(f'BEGIN {name}', flush=True)
        with (out/(name+'.log')).open('w') as log:
            command = [sys.executable, *map(str, arguments)]
            r = subprocess.run(command, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT)
        stages.append(dict(name=name, command=command, returncode=r.returncode))
        assert r.returncode == 0, f'{name} failed; see {out/(name+".log")}'
        print(f'PASS {name}', flush=True)

    try:
        derived = out/'sampled.inp'
        run('sampling', [ROOT/'arcade/tools/sample_mame_inp.py', a.movie,
                         '--port-trace', a.trace, '--captured-groups', '--output', derived])
        ledger = input_ledger(a.original, derived)
        (out/'original-input-diff.json').write_text(json.dumps(ledger, indent=2)+'\n')
        _, source = decode(a.movie)
        _, target = decode(derived)
        source_inputs = [r['ports'] for r in source['runs'] for _ in range(r['frames'])]
        target_inputs = [r['ports'] for r in target['runs'] for _ in range(r['frames'])]
        result['equivalent_input_ticks'] = verify_equivalent_inputs(
            source_inputs, target_inputs, trace['rows'], captured['input_delay_ticks'],
            captured.get('round_transitions', []))
        result['original_input_diff'] = ledger
        capture = [ROOT/'arcade/tools/capture_mame_inp.py', derived, '--mame', a.mame,
                   '--output-dir', out, '--timeout', a.timeout]
        if a.debugger:
            capture += ['--debugger', a.debugger.resolve()]
        run('native-reference', capture)
        run('comparison', [ROOT/'arcade/tools/replay_mame_cuzebox.py', '--movie', derived,
                           '--reference', out, '--elf', a.elf, '--emulator', a.emulator,
                           '--trace-source-movie', a.movie, '--analyze-trace', a.trace,
                           '--round-anchors', '--gameplay-only',
                           '--ticks', captured['requested_native_ticks'], '--output', out/'gameplay.json'])
        gameplay = json.loads((out/'gameplay.json').read_text())
        assert gameplay['passed'] and gameplay['gameplay_complete'], 'Complete gameplay was not verified'
        assert gameplay['input_equivalence_verified'] and not gameplay['sampling_overrides']
        run('pump-decoder', [ROOT/'arcade/tools/verify_pump_decoder.py', '--movie', derived,
                             '--reference', out, '--output', out/'pump-decoder.json'])
        result.update(passed=True, gameplay=gameplay)
    except Exception as error:
        result['error'] = str(error)
        raise
    finally:
        assert sha(a.original) == original_hash and sha(a.movie) == source_hash, 'Source movie was modified'
        result['sources_preserved'] = True
        result['tool_sha256'] = {name:sha(ROOT/'arcade/tools'/name) for name in (
            'complete_sampled_replay.py', 'sample_mame_inp.py', 'capture_mame_inp.py',
            'replay_mame_cuzebox.py', 'verify_pump_decoder.py')}
        result['evidence_sha256'] = {path.name:sha(path) for path in sorted(out.iterdir()) if path.is_file()}
        (out/'verification.json').write_text(json.dumps(result, indent=2)+'\n')
    print('Complete sampled gameplay: PASS', flush=True)


if __name__ == '__main__':
    main()
