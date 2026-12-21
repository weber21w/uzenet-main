"""Original-ROM Custom Combo special profiles and cancel probes; no video dumps."""
import argparse
import hashlib
import json
import os
import subprocess
from pathlib import Path

R = Path(__file__).resolve().parents[1]
O = R / 'build/custom-combo'
O.mkdir(exist_ok=True)
ap = argparse.ArgumentParser(description=__doc__)
mode = ap.add_mutually_exclusive_group()
mode.add_argument('--probe', action='store_true')
mode.add_argument('--cancels', action='store_true')
mode.add_argument('--tails', action='store_true')
args = ap.parse_args()
exe = O / ('capture-tails.exe' if args.tails else 'capture-cancels.exe' if args.cancels else 'capture-moves.exe')
includes = ['tools/vendor/snes9x' + p for p in ('', '/libretro', '/libretro/libretro-common/include', '/apu', '/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe', '-O2', '-std=c++11', '-D__LIBRETRO__',
                *['-I' + p for p in includes], 'tools/capture_custom_combo.cpp',
                'tools/vendor/snes9x/libretro/snes9x_libretro.dll', '-static', '-o', str(exe)], cwd=R, check=True)
sources = ['tools/capture_custom_combo.cpp', 'tools/capture_custom_moves.py',
           'tools/vendor/snes9x/libretro/snes9x_libretro.dll',
           'assets/Street Fighter Alpha 2 (USA).sfc', exe.relative_to(R).as_posix()]
proof = {p: hashlib.sha256((R / p).read_bytes()).hexdigest() for p in sources}
P = [2, 512, 1024]
K = [1, 256, 2048]


def motion(values, name, button, finish):
    directions = {'fireball': [32, 32 | 128, 128],
                  'uppercut': [128, 32, 32 | 128],
                  'tatsu': [32, 32 | 64, 64]}[name]
    for step, direction in enumerate(directions):
        for t in range(finish - 6 + step * 3, finish - 3 + step * 3):
            values[t] |= direction
    values[finish] |= button


def capture(folder, fighter, cases, invulnerable):
    folder.mkdir(exist_ok=True)
    stream = []
    for case in cases:
        case['first_field'] = len(stream)
        values = [0] * 600
        if case['custom']:
            for t in range(126, 130):
                values[t] = 515
        start = case.get('start', 180 if case['source'] == 'heavy' else 186)
        if case['source'] == 'heavy':
            values[start] = P[2]
        else:
            motion(values, case['source'], case.get('button', P[0]), start)
        if 'target' in case:
            finish = start + case['delay']
            if case['target'] == 'normal':
                values[finish] |= K[0]
            else:
                motion(values, case['target'], P[0], finish)
        stream.extend(values)
    plan = dict(fighter=fighter, original_id=0 if fighter == 'Ryu' else 1, victim='Ken' if fighter == 'Ryu' else 'Ryu',
                meter=144, gap=180 if invulnerable else 64, period=600,
                fixture=dict(victim_invulnerability_c3=invulnerable, speed_byte=0), cases=cases,
                source_sha256=proof)
    (folder / 'plan.json').write_text(json.dumps(plan, indent=2) + '\n')
    (folder / 'inputs.txt').write_text(' '.join(map(str, stream)))
    env = dict(os.environ, SFA2_CUSTOM_MOVES='1', SFA2_CUSTOM_CODE='1')
    env.pop('SFA2_CUSTOM_INVULN', None)
    if invulnerable:
        env['SFA2_CUSTOM_INVULN'] = '1'
    subprocess.run([str(exe), str(R / 'assets/Street Fighter Alpha 2 (USA).sfc'), str(folder),
                    str(folder / 'inputs.txt'), '600', '144', str(plan['gap']), str(plan['original_id'])],
                   cwd=R, env=env, check=True)
    print('captured', folder.name, len(cases), 'cases', flush=True)


if args.tails:
    cases = [dict(custom=custom, source=source, target=target, start=320, delay=delay)
             for custom in (False, True)
             for source, target, delays in [('heavy', 'fireball', [12, 24]), ('fireball', 'normal', [14, 26])]
             for delay in delays]
    capture(O / 'moves-ryu-cancels-expiry', 'Ryu', cases, True)
elif args.cancels:
    for invulnerable in (True, False):
        cases = []
        for custom in (False, True):
            for source, target, delays in [('heavy', 'normal', [8, 12, 16, 20]),
                                           ('heavy', 'fireball', [12, 16, 20]),
                                           ('fireball', 'normal', [4, 8, 12, 16, 24, 32, 40]),
                                           ('fireball', 'uppercut', [8, 12, 16, 24])]:
                for delay in delays:
                    cases.append(dict(custom=custom, source=source, target=target, delay=delay))
        capture(O / ('moves-ryu-cancels-whiff' if invulnerable else 'moves-ryu-cancels-contact'), 'Ryu', cases, invulnerable)
else:
    for fighter in (['Ryu'] if args.probe else ['Ryu', 'Ken']):
        cases = []
        for custom in (False, True):
            for source in ('fireball', 'uppercut', 'tatsu'):
                for strength in ([0] if args.probe else range(3)):
                    cases.append(dict(custom=custom, source=source, strength=strength,
                                      button=(K if source == 'tatsu' else P)[strength]))
        capture(O / ('moves-ryu-probe' if args.probe else f'moves-{fighter.lower()}-profiles'), fighter, cases, True)
