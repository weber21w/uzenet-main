"""Observe health, pending damage and lethal decisions for real input commands.

Only initial health/root positions are controlled WRAM setup. No ROM patches,
process replacement or forced damage are used. Missing contacts are recorded,
never counted as successful verification of an attack.
"""
import argparse
import ctypes as C
import json
import struct
from pathlib import Path
from capture_reference import capture, EXPECTED
from capture_mechanics import FIGHTERS, PROJECTILES, RUSHES

R = Path(__file__).resolve().parents[1]
O = R / 'build/actors'
parser=argparse.ArgumentParser();parser.add_argument('--close-only',action='store_true');args=parser.parse_args()
prefix='native-close-damage-queues' if args.close_only else 'native-damage-queues'
cases, provenance = [], []
RUSHES[5] = [[7], [], [7, 11]]

for f, name in enumerate(FIGHTERS):
    def experiment(core, advance, saved, device):
        core.retro_get_memory_data.argtypes = [C.c_uint]
        core.retro_get_memory_data.restype = C.c_void_p
        mem = core.retro_get_memory_data(2)
        def word(a): return int.from_bytes(C.string_at(mem + a, 2), 'little')
        def put(a, v): C.memmove(mem + a, struct.pack('<H', v & 65535), 2)
        for _ in range(180): advance([])
        base = C.create_string_buffer(core.retro_serialize_size())
        assert core.retro_serialize(base, len(base))
        for attack in (('close-hp','close-lp','close-lk') if args.close_only else ('hp', 'lp', 'hk', 'lk', 'uppercut', 'sweep', 'roundhouse',
                       'crouch-hk', 'crouch-lk', 'air-kick', 'projectile', 'rush', 'extra')):
            for mode in ('hit', 'block'):
                for hp in (1, 120):
                    assert core.retro_unserialize(base, len(base))
                    for port in (0, 1): core.retro_set_controller_port_device(port, device)
                    gap = 40 if attack.startswith('close-') else 140 if attack in ('projectile', 'rush', 'extra') else 56
                    for a, v in ((0xcab6, 120), (0xcbb6, hp), (0xcb48, 442),
                                 (0xcb4a, 0), (0xcc48, 442 + gap), (0xcc4a, 0)):
                        put(a, v)
                    trace = []
                    for t in range(170):
                        keys = []
                        if attack in ('projectile', 'rush'):
                            pattern = PROJECTILES[f] if attack == 'projectile' else RUSHES[f]
                            j = (t - 12) // 6
                            if 0 <= j < len(pattern) and (t - 12) % 6 < 5:
                                keys = list(pattern[j])
                            if f == 1 and 6 <= t < 18 + len(pattern) * 6:
                                keys = list(set(keys + [0]))
                            if f == 3 and attack == 'projectile':
                                keys = [10] if 12 <= t < 14 else [6] if 16 <= t < 20 else [6, 1] if 20 <= t < 23 else []
                        elif attack == 'extra':
                            keys = ([0, 10] if f == 0 else [5, 0, 10, 11] if f == 3 else []) if 12 <= t < 16 else []
                        elif attack == 'air-kick':
                            keys = [4, 7] if 12 <= t < 14 else [11] if 24 <= t < 28 else []
                        else:
                            if attack in ('uppercut', 'crouch-hk', 'crouch-lk') and 2 <= t < 40: keys = [5]
                            if 12 <= t < 16:
                                keys += {'hp':[10], 'lp':[1], 'hk':[11], 'lk':[8],
                                         'uppercut':[10], 'sweep':[6,8], 'roundhouse':[6,11], 'crouch-hk':[11], 'crouch-lk':[8]}[attack.removeprefix('close-')]
                        advance(keys, [0] if mode == 'block' else [])
                        sp = word(0xcb94)
                        trace.append(dict(field=t, hp=word(0xcbb6), pending=word(0xcbb8),
                                          lethal=word(0xab28), danger=word(0xab26),
                                          dispatch=word(0xcbb4), action=word(0xcbfc),
                                          pc=word(sp+60)*65536+word(sp+62),
                                          attacker_action=word(0xcafc), attacker_dispatch=word(0xcab4),
                                          video=word(0x8892), x=word(0xcc48)))
                    contact = next((q['field'] for q in trace if q['pending'] or q['hp'] < hp), None)
                    damage = hp - min(q['hp'] for q in trace)
                    q = dict(fighter=f, name=name, attack=attack, mode=mode,
                             initial_hp=hp, contact=contact, damage=damage, trace=trace)
                    cases.append(q)
                    print(name, attack, mode, hp, 'contact', contact, 'damage', damage,
                          'queue', max(r['pending'] for r in trace), flush=True)
        (O/(prefix+'-working.json')).write_text(json.dumps(cases, indent=2))
    folder = prefix+'-' + name
    capture(end=0, start=999999, output=folder, resume=R/f'build/strikes-{name}/final.state',
            six_button=True, experiment=experiment)
    provenance.append(json.loads((R/'build'/folder/'capture.json').read_text()))

report = dict(source_sha256=EXPECTED, method=__doc__, provenance=provenance, cases=cases)
(O/(prefix+'-reference.json')).write_text(json.dumps(report, indent=2))
(O/(prefix+'-working.json')).unlink(missing_ok=True)
