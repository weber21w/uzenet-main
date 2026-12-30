#!/usr/bin/env python3
"""Create a Tank Fu 3.2 menu smoke-test manifest using an existing build."""
import argparse
from pathlib import Path
from run_game_test import write_json


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build_directory', type=Path, help='contains TankFu.uze and TankFu.elf')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    root = args.build_directory.resolve()
    for name in ('TankFu.uze', 'TankFu.elf'):
        if not (root/name).is_file():
            parser.error(f'missing {root/name}')
    if args.output.exists():
        parser.error('output already exists')
    write_json(args.output, {
        'version': 1, 'name': 'Tank Fu 3.2 splash progresses across 60 observations',
        'rom': str(root/'TankFu.uze'), 'elf': str(root/'TankFu.elf'),
        'markers': {'input': 'waitForVSync', 'observe': 'update_splash',
                    'timeout_instructions': 100000000},
        'observations': 60, 'wall_timeout_seconds': 120,
        'inputs': [{'mask': 0, 'updates': 60}],
        'fields': {
            'screen': {'region': 'SRAM', 'symbol': 'game', 'type': 'u8', 'enum': {'0': 'splash'}},
            'demo_clock': {'region': 'SRAM', 'symbol': 'game', 'offset': 9, 'type': 'u16'}},
        'assertions': [{'field': 'screen', 'op': 'eq', 'value': 0},
                       {'field': 'demo_clock', 'op': 'changes', 'within': 2},
                       {'field': 'demo_clock', 'op': 'eq', 'value': 59, 'at': 60}],
        'checkpoint_every': 20, 'cycle_budget': 600000,
        'coverage': [{'start': 'update_splash', 'words': 16}]})


if __name__ == '__main__':
    main()
