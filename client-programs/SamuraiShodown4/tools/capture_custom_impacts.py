"""Capture executed Custom Combo damage and victim physics, without video dumps."""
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
mode.add_argument('--edges', action='store_true')
args = ap.parse_args()
exe = O / ('capture-impact-probe.exe' if args.probe else 'capture-impact-edges.exe' if args.edges else 'capture-impacts.exe')
includes = ['tools/vendor/snes9x' + p for p in ('', '/libretro', '/libretro/libretro-common/include', '/apu', '/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe', '-O2', '-std=c++11', '-D__LIBRETRO__', '-DSFA2_CUSTOM_IMPACTS=1',
                *['-I' + p for p in includes], 'tools/capture_custom_combo.cpp',
                'tools/vendor/snes9x/libretro/snes9x_libretro.dll', '-static', '-o', str(exe)], cwd=R, check=True)
sources = ['tools/capture_custom_combo.cpp', 'tools/capture_custom_impact_hooks.h', 'tools/capture_custom_impacts.py',
           'tools/vendor/snes9x/libretro/snes9x_libretro.dll', 'assets/Street Fighter Alpha 2 (USA).sfc', exe.relative_to(R).as_posix()]
proof = {p: hashlib.sha256((R / p).read_bytes()).hexdigest() for p in sources}
P = [2, 512, 1024]
K = [1, 256, 2048]


def motion(values, name, button, finish):
    directions = {'fireball': [32, 160, 128], 'uppercut': [128, 32, 160], 'tatsu': [32, 96, 64]}[name]
    for step, direction in enumerate(directions):
        for t in range(finish - 6 + step * 3, finish - 3 + step * 3):
            values[t] |= direction
    values[finish] |= button


def capture(name, fighter, cases):
    folder = O / name
    folder.mkdir(exist_ok=True)
    stream = []
    presets = []
    for case in cases:
        case['first_field'] = len(stream)
        values = [0] * 600
        if case['custom']:
            for t in range(126, 130):
                values[t] = 515
        if case['guard']:
            for t in range(179, 360):
                values[t] |= (128 | (32 if case['move'] == 'sweep' else 0)) << 16
        if case['move'] in ('punch', 'kick', 'sweep'):
            values[180] |= (P if case['move'] == 'punch' else K)[case['strength']]
            if case['move'] == 'sweep':
                for t in range(178, 210):
                    values[t] |= 32
        elif case['move'] == 'chain':
            for finish in (186, 224, 262, 300):
                motion(values, 'uppercut', P[0], finish)
        else:
            motion(values, case['move'], (K if case['move'] == 'tatsu' else P)[case['strength']], 186)
        stream.extend(values)
        presets.append(f"{case.get('owner_hp', 144)} {case.get('victim_hp', 144)} {case.get('combo', -1)}")
    plan = dict(fighter=fighter, original_id=0 if fighter == 'ryu' else 1, victim='ken' if fighter == 'ryu' else 'ryu',
                period=600, gap=32, meter=144, cases=cases,
                fixtures='HP seeds applied at field 175; nonnegative combo seeds overwrite victim +$4F at damage routine entry. Other combat state evolves normally. Speed byte fixed at zero.',
                source_sha256=proof)
    (folder / 'plan.json').write_text(json.dumps(plan, indent=2) + '\n')
    (folder / 'inputs.txt').write_text(' '.join(map(str, stream)))
    (folder / 'presets.txt').write_text('\n'.join(presets) + '\n')
    env = dict(os.environ, SFA2_CUSTOM_PRESETS=str(folder / 'presets.txt'))
    for key in ('SFA2_CUSTOM_MOVES', 'SFA2_CUSTOM_CODE', 'SFA2_CUSTOM_INVULN'):
        env.pop(key, None)
    subprocess.run([str(exe), str(R / 'assets/Street Fighter Alpha 2 (USA).sfc'), str(folder),
                    str(folder / 'inputs.txt'), '600', '144', '32', str(plan['original_id'])], cwd=R, env=env, check=True)
    print('captured', name, len(cases), 'cases', flush=True)


if args.edges:
    cases = [dict(custom=custom, guard=False, move=move, strength=2, owner_hp=hp[0], victim_hp=hp[1], combo=combo)
             for custom in (False, True) for move in ('punch', 'fireball')
             for hp in ((32, 144), (144, 32), (32, 32)) for combo in (0, 4, 31)]
    capture('damage-edges-ryu', 'ryu', cases)
else:
    moves = [('punch', 0), ('punch', 2), ('sweep', 2)] + [(name, strength) for name in ('fireball', 'uppercut', 'tatsu') for strength in ([0] if args.probe else range(3))]
    for fighter in (['ryu'] if args.probe else ['ryu', 'ken']):
        cases = [dict(custom=custom, guard=guard, move=move, strength=strength)
                 for custom in (False, True) for guard in ([False] if args.probe else (False, True)) for move, strength in moves]
        if not args.probe:
            cases += [dict(custom=custom, guard=False, move='chain', strength=0) for custom in (False, True)]
        capture(('damage-probe-' if args.probe else 'damage-main-') + fighter, fighter, cases)
