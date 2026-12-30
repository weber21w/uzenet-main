#!/usr/bin/env python3
"""Run Tank Fu 3.2 local-game checks using a supplied non-JAMMA build."""
import argparse
import copy
import json
from pathlib import Path

from run_game_test import run, write_json


def suite(build, exe, output):
    build, exe, output = build.resolve(), exe.resolve(), output.resolve()
    for name in ('TankFu.uze', 'TankFu.elf'):
        if not (build/name).is_file():
            raise ValueError(f'missing {build/name}')
    output.mkdir(parents=True, exist_ok=False)
    base = {
        'version': 1, 'rom': str(build/'TankFu.uze'), 'elf': str(build/'TankFu.elf'),
        'markers': {'input': 'waitForVSync', 'observe': 'waitForVSync',
                    'timeout_instructions': 100000000},
        'wall_timeout_seconds': 180, 'observations': 120,
        'fields': {'screen': {'region': 'SRAM', 'symbol': 'game', 'type': 'u8'},
                   'selection': {'region': 'SRAM', 'symbol': 'game', 'offset': 19, 'type': 'u8'},
                   'paused': {'region': 'SRAM', 'symbol': 'game', 'offset': 2, 'type': 'u8'}},
        'checkpoint_every': 60,
    }
    cases = {
        'boot': ([(0, 120)], [('screen', 0, 120), ('selection', 0, 120)]),
        'menu': ([(0, 10), (32, 2), (0, 18), (16, 2), (0, 88)],
                 [('selection', 1, 25), ('selection', 0, 50), ('screen', 0, 120)]),
        'local-game': ([(0, 10), (8, 2), (0, 18), (8, 2), (0, 18), (8, 2),
                       (0, 38), (8, 2), (0, 18), (8, 2), (0, 8)],
                       [('screen', 2, 25), ('screen', 3, 90), ('paused', 1, 100),
                        ('screen', 3, 120), ('paused', 0, 120)]),
    }
    results = []
    for name, (inputs, expected) in cases.items():
        manifest = copy.deepcopy(base)
        manifest.update(name=f'Tank Fu {name}', inputs=[{'mask': m, 'updates': n} for m, n in inputs],
                        assertions=[{'field': f, 'op': 'eq', 'value': v, 'at': at} for f, v, at in expected])
        path = output/f'{name}.json'
        write_json(path, manifest)
        result = run(path, exe, output/name)
        results.append({'name': name, **result})
        if result['status'] == 'pass':
            resumed = run(output/name/'manifest.json', exe, output/f'{name}-resume',
                          output/name/'checkpoint-60.lct')
            if resumed['status'] == 'pass':
                original = (output/name/'logical.jsonl').read_bytes().splitlines()[1:]
                restored = (output/f'{name}-resume'/'logical.jsonl').read_bytes().splitlines()[1:]
                if original != restored:
                    resumed = {'status': 'fail', 'reason': 'checkpoint replay trace differs'}
            results.append({'name': f'{name}-resume', **resumed})
        print(f'{name}: {result["status"]}', flush=True)
    summary = {'status': 'pass' if all(r['status'] == 'pass' for r in results) else 'fail',
               'tests': results}
    write_json(output/'suite.json', summary)
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build_directory', type=Path)
    parser.add_argument('--emulator', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    try:
        result = suite(args.build_directory, args.emulator, args.output)
    except (OSError, ValueError, RuntimeError) as exc:
        parser.exit(2, f'{exc}\n')
    print(json.dumps(result))
    return 0 if result['status'] == 'pass' else 1


if __name__ == '__main__':
    raise SystemExit(main())
