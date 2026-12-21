"""Retain original Ryu/Ken Custom Combo profiles and executed cancel contracts.

Refresh with capture_custom_moves.py and capture_custom_moves.py --cancels.
--check validates retained resources without any research captures or emulator.
The binary is an integration resource, not an enabled AVR feature.
"""
import argparse
import collections
import csv
import hashlib
import json
import struct
from pathlib import Path

R = Path(__file__).resolve().parents[1]
O = R / 'build/custom-combo'
RESOURCE = R / 'assets/custom-combo-moves.json'
BINARY = R / 'assets/custom-combo-moves.bin'
ROM_SHA = '910a29f834199c63c22beddc749baba746da9922196a553255deade59f4fc127'
OWNER_OFFSETS = [4, 5, 6, 7, 0x30, 0x5c, 0x5e, 0xe1, 0x27, 0xc3, 0x6f, 0xd3, 0x7d]
OTHER_OFFSETS = [4, 5, 63]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def cancel(pc, owner, other, gates):
    mode, primary, action, substate, airborne, timer, locked, window, custom_move, protected, busy, locked2, fresh = owner
    if pc == 0xc1108c:
        return bool(custom_move and not locked and fresh & 0x77)
    assert pc == 0xc10e37
    # This is the ground-special entry. The air-special entry is $0E58.
    recovery_exit = (mode, primary, action, substate) == (2, 2, 4, 0)
    if not recovery_exit:
        if airborne or (mode, primary) != (2, 0):
            return False
        if timer:
            if locked:
                return False
        elif action == 14:
            return False
        if action in (16, 18):
            return False
        if action == 10 and not (window or custom_move):
            return False
        if protected:
            return False
    if busy:
        return False
    if not timer:
        if any(gates) or locked2 or tuple(other[:2]) == (2, 12) or other[2] & 128:
            return False
    return True


def records(path):
    """A pair of records per actual actor update, never per assumed video tick."""
    pending = None
    with path.open('rb') as stream:
        while raw := stream.read(708):
            assert len(raw) == 708, path
            field, base, phase = struct.unpack_from('<IHB', raw)
            assert base == 0x700 and phase in (0, 1)
            if not phase:
                assert pending is None
                pending = raw
            else:
                assert pending is not None and struct.unpack_from('<I', pending)[0] == field
                yield field, pending[8:648], raw[8:648], raw[648:664], raw[664:680], raw[680:708]
                pending = None
    assert pending is None


def impact(raw, rom):
    # Same retained 13-field intermediate as export_special_impacts.py.
    return [rom[0x1fa0f8 + (raw[4] & 31) * 32 + 16], raw[10], raw[11], raw[13] & 31,
            raw[5] & 15, raw[9], raw[14] & 127, raw[8],
            (raw[4] >> 7) + ((raw[4] >> 5) & 2), int(bool(raw[16])), raw[20],
            (raw[6] & 63) | (64 if raw[4] & 128 or raw[9] in (4, 7, 28) else 0) | (raw[14] & 128), raw[15]]


def pack(resource):
    directory = b''.join(struct.pack('<HB', p['first'], p['updates']) for p in resource['profiles'])
    frames = b''.join(struct.pack('<BBbBBB', *frame) for frame in resource['frames'])
    return directory + frames


def validate(resource, binary):
    assert resource['source_rom_sha256'] == ROM_SHA and not resource['runtime_implemented']
    assert len(resource['profiles']) == 18 and len(resource['frames']) == 705
    next_frame = 0
    for profile in resource['profiles']:
        assert profile['first'] == next_frame
        assert 0 < profile['updates'] < 256
        next_frame += profile['updates']
    assert next_frame == len(resource['frames'])
    for frame in resource['frames']:
        pose, lift, dx, shape, flags, attack = frame
        assert 0 <= shape < resource['shared_tables']['motion_shapes']['elements']
        assert 0 <= attack < resource['shared_tables']['special_impacts']['elements']
        assert 0 <= lift < 128 and -128 <= dx < 128 and 0 <= flags < 32
    for pc, a, b, g, accepted in resource['cancel_vectors']:
        assert cancel(pc, bytes.fromhex(a), bytes.fromhex(b), bytes.fromhex(g)) == bool(accepted)
    assert binary == pack(resource)
    assert len(binary) == resource['storage']['animation_and_collision_bytes'] == 4284
    assert hashlib.sha256(binary).hexdigest() == resource['binary_sha256']


def recover():
    rom = (R / 'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
    assert hashlib.sha256(rom).hexdigest() == ROM_SHA
    old = json.loads((R / 'build/recovered-combat/motion-profiles.json').read_text())
    mapping = json.loads((R / 'build/recovered-combat/motion-pose-mapping.json').read_text())
    impacts = json.loads((R / 'build/recovered-combat/special-recovery.json').read_text())['records']
    frames, profiles, controls, case_summaries = [], [], [], []
    vectors = set()
    gate_counts = collections.Counter()
    baseline_frames = observed_updates = 0
    source_sha = {}

    def remember(path):
        source_sha[path.relative_to(R).as_posix()] = sha(path)

    for path in ('build/recovered-combat/motion-profiles.json', 'build/recovered-combat/motion-pose-mapping.json',
                 'build/recovered-combat/special-recovery.json'):
        remember(R / path)

    for fighter, name in enumerate(('ryu', 'ken')):
        folder = O / f'moves-{name}-profiles'
        plan = json.loads((folder / 'plan.json').read_text())
        assert len(plan['cases']) == 18 and plan['fixture']['victim_invulnerability_c3']
        group = [[] for _ in plan['cases']]
        eligible_normal = collections.defaultdict(set)
        for row in csv.reader((folder / 'gates.csv').open()):
            if row[2] == 'c1108c':
                owner = bytes.fromhex(row[5])
                if owner[0x27] and not owner[0x5e]:
                    eligible_normal[int(row[0]) // 600].add(int(row[0]))
        for field, before, after, desc, boxes, attack in records(folder / 'moves.bin'):
            observed_updates += 1
            if after[5] == 0 and after[6] == 14 and field % 600 >= 180:
                assert not after[46], 'Whiff profile must have no contact pause'
                assert int.from_bytes(after[62:64], 'little') == 144
                group[field // 600].append((field, after, desc, boxes, attack))
        for index, (case, rows) in enumerate(zip(plan['cases'], group)):
            assert rows
            slot = fighter * 12 + {'fireball': 0, 'uppercut': 3, 'tatsu': 9}[case['source']] + case['strength']
            old_first, old_count = old['profiles'][slot]
            if not case['custom']:
                assert old_count == len(rows)
            first, spawn = len(frames), None
            origin = int.from_bytes(rows[0][1][9:11], 'little')
            previous_x = 0
            normal_cancel_updates = []
            evidence = []
            for age, (field, actor, desc, boxes, raw_attack) in enumerate(rows, 1):
                pose = mapping[f'{name}/{actor[33]}']['library_pose']
                shape = [sum(1 << j for j in range(4) if desc[j]),
                         [list(struct.unpack_from('<bbbB', boxes, j * 4)) for j in range(4)]]
                shape_id = old['shapes'].index(shape)
                height = int.from_bytes(actor[76:78], 'little') - int.from_bytes(actor[12:14], 'little')
                lift = round(height * 5 / 7)
                flags = int(bool(actor[48])) | ((height * 5 - lift * 7 + 3) << 2)
                if case['source'] == 'fireball' and actor[0x86] and spawn is None:
                    spawn = age
                    flags |= 2
                x = round((int.from_bytes(actor[9:11], 'little') - origin) * 25 / 32)
                dx, previous_x = x - previous_x, x
                attack_id = impacts.index(impact(raw_attack, rom)) if desc[3] else 0
                if not case['custom']:
                    old_frame = old['frames'][old_first + age - 1]
                    assert [pose, lift, shape_id] == [old_frame[0], old_frame[1], old_frame[3]]
                    assert flags == old_frame[4]
                    if desc[3]:
                        assert raw_attack.hex() == old['attack_records'][old_first + age - 1]
                    baseline_frames += 1
                else:
                    assert actor[0x27] and actor[0x5c]
                    frames.append([pose, lift, dx, shape_id, flags, attack_id])
                    # This records the update in which the original calls its
                    # normal-cancel gate with +$27 set and +$5E clear.
                    if field in eligible_normal[index]:
                        normal_cancel_updates.append(age)
                    evidence.append([actor[33], int.from_bytes(actor[26:28], 'little'), actor[30],
                                     actor[7], actor[0x5e]])
            row = dict(fighter=name, move=case['source'], strength=case['strength'], updates=len(rows),
                       projectile_spawn_update=spawn)
            if case['custom']:
                row.update(first=first, normal_cancel_gate_updates=normal_cancel_updates, animation_evidence=evidence)
                profiles.append(row)
            else:
                controls.append(row)

    for suffix in ('whiff', 'contact', 'expiry'):
        folder = O / f'moves-ryu-cancels-{suffix}'
        plan = json.loads((folder / 'plan.json').read_text())
        assert len(plan['cases']) == (8 if suffix == 'expiry' else 36)
        summaries = [dict(**case, scene=suffix, observed_normal_starts=[], observed_special_starts=[],
                          accepted_gates=[], rejected_gate_count=0) for case in plan['cases']]
        for row in csv.reader((folder / 'gates.csv').open()):
            field, base, entry, exit_pc, result, raw_a, raw_b, raw_g = row
            assert int(base) == 0x700
            field, pc, result = int(field), int(entry, 16), int(result)
            a, b, g = bytes.fromhex(raw_a), bytes.fromhex(raw_b), bytes.fromhex(raw_g)
            owner = bytes(a[j] for j in OWNER_OFFSETS)
            other = bytes(b[j] for j in OTHER_OFFSETS)
            assert cancel(pc, owner, other, g) == bool(result), row
            vectors.add((pc, owner.hex(), other.hex(), g.hex(), result))
            gate_counts[f'{entry}:{result}'] += 1
            if result:
                summaries[field // 600]['accepted_gates'].append([field % 600, entry, a[0x5c], a[0x27]])
            else:
                summaries[field // 600]['rejected_gate_count'] += 1
        for field, before, after, desc, boxes, attack in records(folder / 'moves.bin'):
            observed_updates += 1
            if field % 600 < 175:
                continue
            summary = summaries[field // 600]
            if after[5] == 0 and after[6] == 10 and (before[6] != 10 or before[7] == 0):
                summary['observed_normal_starts'].append([field % 600, after[0x76], after[0x77], after[0x27], after[0x5c]])
            if after[5] == 0 and after[6] == 14 and before[6] != 14:
                summary['observed_special_starts'].append([field % 600, after[0xb6], after[0x77], after[0x27], after[0x5c]])
        if suffix == 'expiry':
            for summary in summaries:
                if summary['custom'] and summary['delay'] in (24, 26):
                    field = 320 + summary['delay']
                    entry = 'c10e37' if summary['source'] == 'heavy' else 'c1108c'
                    assert [field, entry, 0, 1] in summary['accepted_gates']
                    starts = summary['observed_special_starts'] if summary['source'] == 'heavy' else summary['observed_normal_starts']
                    assert starts[-1][0] == field and starts[-1][-2:] == [0, 0]
        case_summaries.extend(summaries)

    for name in ('moves-ryu-profiles', 'moves-ken-profiles', 'moves-ryu-cancels-whiff', 'moves-ryu-cancels-contact', 'moves-ryu-cancels-expiry'):
        for filename in ('plan.json', 'inputs.txt', 'moves.bin', 'gates.csv', 'selections.csv', 'code.csv'):
            remember(O / name / filename)
    assert len(frames) == 705 and baseline_frames == 958 and len(profiles) == 18
    assert gate_counts['c1108c:1'] > 0 and gate_counts['c10e37:0'] > 0

    # Verify shared IDs against the bytes actually installed in the current
    # asset bank. None of the Custom Combo frames needs another shape/impact.
    meta = json.loads((R / 'build/audio-fifo/assets.json').read_text())
    pack_data = (R / 'build/audio-fifo/WALK.DAT').read_bytes()
    shared = {}
    for name in ('motion_shapes', 'special_impacts'):
        table = meta['fighter_tables'][name]
        offset = meta['fighter_tables_offset'] + table['offset']
        raw = pack_data[offset:offset + table['bytes']]
        if name == 'motion_shapes':
            expected = b''.join(b''.join(struct.pack('<bbbB', *b) for b in boxes) + bytes([mask])
                                for mask, boxes in old['shapes'])
        else:
            expected = bytes(v for record in impacts for v in record[:8] + [record[12]] + record[8:12])
        assert raw == expected, name
        shared[name] = dict(elements=table['bytes'] // table['element_bytes'],
                            bytes=table['bytes'], sha256=hashlib.sha256(raw).hexdigest())

    resource = dict(schema=1, source_rom_sha256=ROM_SHA, runtime_implemented=False,
                    scope='Grounded Ryu/Ken Hadouken, Shoryuken and Tatsumaki, all strengths; targeted Ryu cancel probes. Other fighters and air specials remain open.',
                    profiles=profiles, frames=frames, baseline_controls=controls, shared_tables=shared,
                    binary_layout=dict(profile_directory='<HB> first frame index, count; 9 profiles per fighter in fireball/uppercut/tatsu strength order',
                                       frame='<BBbBBB> library pose, scaled lift, captured scaled dx, existing motion shape ID, ordinary motion flags, existing special impact ID',
                                       frame_offset=54),
                    storage=dict(animation_and_collision_bytes=54 + len(frames) * 6,
                                 additional_sprite_frames=0, additional_shapes=0, additional_base_impacts=0,
                                 includes_runtime_logic=False, includes_custom_damage_or_victim_physics=False),
                    cancel_owner_offsets=OWNER_OFFSETS, cancel_other_offsets=OTHER_OFFSETS,
                    cancel_vectors=sorted(vectors), cancel_cases=case_summaries,
                    rules=dict(special_to_normal_gate='C1:108C requires move flag +$27 nonzero, lock +$5E zero and a fresh attack bit. It does not test contact or the remaining +$5C timer.',
                               special_gate='C1:0E37 allows eligible ground specials/normals during active Custom Combo once +$5E clears; the old normal E1 window is bypassed by +$27. Startup/super/dizzy and airborne ground-entry restrictions still apply.',
                               persistent_move_flag='Do not equate +$27 with the running timer: it is latched for the move. Targeted expiry cases are retained below.',
                               expiry_tail='Ryu heavy punch to Hadouken and Hadouken to light kick still cancel after +$5C reaches zero. The destination move starts without the Custom Combo flag.',
                               call_sites='A legal common predicate does not mean every move invokes that gate on every update. Per-profile observed normal-gate updates are retained.'),
                    validation=dict(passed=True, controller_cases=116, profile_cases=36, cancel_cases=80,
                                    matched_baseline_profile_frames=baseline_frames, custom_profile_updates=len(frames),
                                    expiry_cases=8, matched_post_expiry_cancels=2,
                                    observed_actor_updates=observed_updates, matched_cancel_gates=dict(gate_counts)),
                    source_sha256=source_sha,
                    remaining=['Integrate the mode, current-step input ordering, per-move cancel opportunities and sticky move flag into the AVR runtime.',
                               'Recover Custom Combo damage modifiers, victim launch/reaction tables, projectile and air-special behavior, and other fighters.',
                               'Captured dx includes this scene\'s approach, pushbox and arena constraints; separate automatic drift from move physics before general runtime use.',
                               'Test normal contact chains, jump/air cancels and other special-to-special pairs, and expand the expiry cases to other moves.',
                               'Budget runtime flash and deterministic state, then verify rollback and timing.'])
    binary = pack(resource)
    resource['binary_sha256'] = hashlib.sha256(binary).hexdigest()
    return resource, binary


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--check', action='store_true')
    args = ap.parse_args()
    if args.check:
        resource, binary = json.loads(RESOURCE.read_text()), BINARY.read_bytes()
    else:
        resource, binary = recover()
    validate(resource, binary)
    if not args.check:
        RESOURCE.write_text(json.dumps(resource, indent=2) + '\n')
        BINARY.write_bytes(binary)
        (O / 'moves-contract-checks.json').write_text(json.dumps(resource['validation'], indent=2) + '\n')
    print('PASS:', len(resource['profiles']), 'Custom Combo profiles;', len(resource['frames']), 'updates;',
          sum(resource['validation']['matched_cancel_gates'].values()), 'cancel gate calls;', len(binary), 'SPI data bytes')


if __name__ == '__main__':
    main()
