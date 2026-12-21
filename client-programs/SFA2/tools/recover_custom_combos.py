"""Recover Custom Combo contracts from the original ROM, or check retained vectors.

Run capture_custom_combos.py, --contracts and --combat first to refresh evidence.
--check uses the compact resource only; captures are not game build dependencies.
This does not enable Custom Combos in the AVR runtime.
"""
import argparse
import collections
import csv
import hashlib
import json
import struct
import sys
from pathlib import Path

R = Path(__file__).resolve().parents[1]
O = R / 'build/custom-combo'
RESOURCE = R / 'assets/custom-combos.json'
OFFSETS = [4, 5, 6, 7, 0x2c, 0x2d, 0x2e, 0x30, 0x59, 0x5c,
           0x6a, 0x70, 0x71, 0x74, 0x8f, 0xbe, 0xbf, 0xd2, 0xe3, 0xed]
ROM_SHA = '910a29f834199c63c22beddc749baba746da9922196a553255deade59f4fc127'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def routine(pc, before, effect):
    """Predicted outputs of two short SNES routines, not a gameplay substitute."""
    result = bytearray(before)
    if pc == 0xc1c1b0:
        if result[9]:
            result[9] -= 1
            if not result[9]:
                result[12] = 0
                effect &= ~1  # Caller passes the actor's one bit, not all of $EF.
    elif pc == 0xc1c388:
        if result[9]:
            meter = (int.from_bytes(result[15:17], 'little') - 1) & 65535
            if meter & 32768:
                meter = 0
            result[15:17] = meter.to_bytes(2, 'little')
    else:
        raise AssertionError(hex(pc))
    return result, effect


def recognizes(fresh, alternate):
    punches, kicks = fresh & 7, (fresh >> 4) & 7
    return bool(punches and kicks and
                (alternate or punches.bit_count() >= 2 or kicks.bit_count() >= 2))


def snapshots(path):
    state = bytearray(1280)
    expected_field = 0
    with path.open('rb') as stream:
        while header := stream.read(6):
            assert len(header) == 6
            field, count = struct.unpack('<IH', header)
            assert field == expected_field, (path, field, expected_field)
            expected_field += 1
            delta = stream.read(count * 3)
            assert len(delta) == count * 3
            for index, value in struct.iter_unpack('<HB', delta):
                assert index < len(state)
                state[index] = value
            yield field, state


def check_vectors(resource):
    for pc, before, effect, after, target_effect in resource['routine_vectors']:
        got, got_effect = routine(pc, bytes.fromhex(before), effect)
        assert (got.hex(), got_effect) == (after, target_effect)
    for fresh, alternate, accepted in resource['recognizer_vectors']:
        assert recognizes(fresh, alternate) == bool(accepted)
    for record in resource['initializer_vectors']:
        before, after = map(bytes.fromhex, record)
        assert after[9] == after[12] == before[15] + 30
        assert after[14] == min(12 if before[7] else before[15] >> 4, 9)
        assert after[17] == 0
        assert after[15:17] == before[15:17]


def recover():
    proof = {}
    matrix = []
    contexts = []
    combat = []
    routine_vectors = set()
    input_vectors = set()
    initializer_vectors = set()
    calls = collections.Counter()
    eligible = collections.Counter()
    active_hitpause = collections.Counter()
    initialization_checks = input_checks = fields = 0

    def remember(path):
        proof[path.relative_to(R).as_posix()] = sha(path)

    for folder in sorted(O.glob('*-meter-*')):
        if not (folder.name.startswith('ryu-') or folder.name.startswith('contract-') or folder.name.startswith('combat-')):
            continue
        plan = json.loads((folder / 'plan.json').read_text())
        for name in ('plan.json', 'inputs.txt', 'actors.journal', 'changes.csv', 'updates.csv'):
            remember(folder / name)
        changes = list(csv.reader((folder / 'changes.csv').open()))
        assert all(len(v) == 16 for v in changes), folder
        case_rows = []
        for i, case in enumerate(plan['cases']):
            selected = [v for v in changes if int(v[0]) // 600 == i and v[1] == '0']
            starts = [v for v in selected if v[2] == 'c11352']
            expires = [v for v in selected if v[2] == 'c1c1bd']
            interrupted = [v for v in selected if v[2] == 'c1da83']
            assert len(starts) <= 1 and len(expires) <= 1 and len(interrupted) <= 1
            row = dict(name=case['name'], meter=plan['meter'], activated=bool(starts))
            if 'buttons' in case:
                row['buttons'] = case['buttons']
            if starts:
                row.update(active_field=int(starts[0][0]) % 600,
                           duration_updates=int(starts[0][5]),
                           expiry_field=int(expires[0][0]) % 600 if expires else None,
                           interrupted_field=int(interrupted[0][0]) % 600 if interrupted else None)
                assert row['duration_updates'] == plan['meter'] + 30
            if folder.name.startswith('ryu-'):
                expected = i < 18 and plan['meter'] >= 48
                assert row['activated'] == expected, (folder, case, row)
                if expected:
                    assert row['active_field'] == 164
                    assert row['expiry_field'] == 164 + plan['meter'] + 30
                matrix.append(row)
            elif folder.name.startswith('contract-'):
                expected = case['name'] in ('idle-PPK', 'idle-KKP', 'crouch', 'air', 'walk', 'jab-cancels')
                assert row['activated'] == expected, (folder, case, row)
                if expected:
                    assert row['expiry_field'] - row['active_field'] == plan['meter'] + 30
                contexts.append(row)
            else:
                assert row['activated'] == (not case['name'].endswith('-control'))
                combat.append(row)
            case_rows.append(row)

        # Check all field-level states of idle matrix cases, and retain actual
        # contact/motion observations separately from the routine contracts.
        prior_hp = [None] * len(case_rows)
        prior_action = [None] * len(case_rows)
        previous_x = None
        for field, state in snapshots(folder / 'actors.journal'):
            fields += 1
            i, local = divmod(field, 600)
            row = case_rows[i]
            if folder.name.startswith('ryu-') and row['activated']:
                start = row['active_field']
                if local >= start:
                    assert state[0x5c] == max(0, plan['meter'] + 30 - (local - start))
                    assert int.from_bytes(state[0xbe:0xc0], 'little') == max(0, plan['meter'] - (local - start))
            if folder.name == 'contract-meter-144' and i == 0 and 165 <= local <= 190:
                x = int.from_bytes(state[8:11], 'little')
                if previous_x is not None:
                    assert x - previous_x == 4 * 256
                previous_x = x
            if folder.name.startswith('combat-'):
                hp = [int.from_bytes(state[b+62:b+64], 'little') for b in (0, 640)]
                if hp != prior_hp[i]:
                    row.setdefault('health_changes', []).append([local, *hp])
                    prior_hp[i] = hp
                action = list(state[5:8])
                if action != prior_action[i]:
                    row.setdefault('owner_action_changes', []).append([local, *action])
                    prior_action[i] = action
                if state[0x5c] and state[46]:
                    row['active_contact_pause_fields'] = row.get('active_contact_pause_fields', 0) + 1

        path = folder / 'calls.csv'
        if path.exists():
            remember(path)
            pending = {}
            setups = {}
            for row in csv.reader(path.open()):
                assert len(row) == 11, (path, row)
                field, pc, base = int(row[0]), int(row[1], 16), int(row[2])
                state = bytes.fromhex(row[4])
                assert len(state) == len(OFFSETS)
                bit = 1 if base == 0x700 else 2
                effect = int(bool(int(row[5]) & bit))
                if pc in (0xc1c1b0, 0xc1c388):
                    assert (base, pc) not in pending
                    pending[base, pc] = state, effect, field
                elif pc in (0xc1c1bf, 0xc1c396):
                    entry = 0xc1c1b0 if pc == 0xc1c1bf else 0xc1c388
                    before, before_effect, start = pending.pop((base, entry))
                    assert start == field
                    expected, expected_effect = routine(entry, before, before_effect)
                    assert (expected, expected_effect) == (state, effect), (path, row)
                    calls[f'{entry:06X}'] += 1
                    if before[9]:
                        eligible[f'{entry:06X}'] += 1
                        if before[6]:
                            active_hitpause[f'{entry:06X}'] += 1
                    routine_vectors.add((entry, before.hex(), before_effect, state.hex(), effect))
                elif pc == 0xc112de:
                    assert base not in setups
                    setups[base] = state
                elif pc == 0xc11362:
                    before = setups.pop(base)
                    initializer_vectors.add((before.hex(), state.hex()))
                    initialization_checks += 1
            assert not pending and not setups, path

        path = folder / 'recognition.csv'
        if path.exists():
            remember(path)
            # $1155 shares its return labels with the outer recognizer.
            # Calls are synchronous: the final return before the next $111B
            # entry is the outer result; earlier returns belong to that helper.
            group = []
            groups = []
            for row in csv.reader(path.open()):
                field, pc, base, value, fresh, alternate = [int(v, 16) if i == 1 else int(v) for i, v in enumerate(row)]
                if pc == 0xc6111b:
                    if group:
                        groups.append(group)
                    group = []
                group.append((field, pc, base, value, fresh, alternate))
            if group:
                groups.append(group)
            for group in groups:
                field, pc, base, _, fresh, alternate = group[0]
                assert pc == 0xc6111b and 2 <= len(group) <= 4
                assert all(v[0] == field and v[2] == base and v[4:] == (fresh, alternate) for v in group)
                value = group[-1][3]
                assert bool(value) == recognizes(fresh, alternate), (path, group)
                input_checks += 1
                input_vectors.add((fresh, alternate, value))

    assert len(matrix) == 105 and len(contexts) == 40 and len(combat) == 8
    assert initialization_checks == 29 and sum(calls.values()) > 110000 and input_checks > 8000
    assert all(active_hitpause.values()) and len(active_hitpause) == 2
    by_name = {r['name']: r for r in combat}
    assert by_name['jab-hit']['health_changes'][-1][2] < 144
    assert by_name['jab-block']['health_changes'] == [[0, 144, 144]]
    assert by_name['receive-hit']['interrupted_field'] == 188
    assert by_name['fireball']['health_changes'][-1][2] == 138
    assert by_name['fireball-control']['health_changes'][-1][2] == 132
    for name in ('capture.exe', 'capture-contract.exe', 'capture-combat.exe'):
        remember(O / name)
    remember(R / 'tools/vendor/snes9x/libretro/snes9x_libretro.dll')
    return dict(schema=1, reference='Street Fighter Alpha 2 (USA), original SNES ROM',
                source_rom_sha256=ROM_SHA, runtime_implemented=False,
                rules=dict(minimum_meter=48, meter_cap=144, level_unit=48,
                           activation='Two freshly pressed punches plus one freshly pressed kick, or two freshly pressed kicks plus one freshly pressed punch, in the same input update.',
                           recognizer='C6:111B-1162; $1D81 nonzero relaxes the three-button test to one fresh punch plus one fresh kick. This alternate setting is disassembly-only evidence.',
                           activation_gate='C1:01ED-023C; grounded normals cannot activate, airborne activation is supported. Current action/state restrictions still need targeted fixtures.',
                           duration='Meter at active-mode initialization plus 30 eligible timer calls; do not convert this to a fixed number of video fields.',
                           duration_offset=0x5c, active_marker_offset=0x71,
                           duration_marker='Actor+$71 stores the initial duration; actor+$5C counts down. Actor+$74 belongs to the victim reaction/juggle path, not the owner timer.',
                           meter='Drain one unit per C1:C388 call while +$5C is nonzero; clamp signed underflow to zero. Positive meter awards are suppressed by +$71.',
                           hitstop='Both timer routines continue while actor+$2E contact pause is nonzero in the captured Ryu/Ken cases.',
                           expiry='When +$5C reaches zero, clear +$71 and the actor bit in global $EF.',
                           initial_invulnerability='C1:1326-134A sets +$8F to min(meter >> 4, 9) grounded, or 9 airborne; lifetime/consumption remains a separate audit.',
                           idle_drift_fixed_8_8=1024,
                           idle_drift='C1:BCCF-BCDC uses 4 original-coordinate pixels per update. Attacks use fighter/normal-specific values via BF:A57A; collisions and movement gates apply.',
                           taking_hit='Observed C1:DA7B/DA83 clearing +$5C/+71 on the next hurt initialization, after C0:AAF5 spends another 48 meter units.',
                           special_timelines='Ryu special initializers choose separate Custom Combo animation IDs when +$27 is set; use recovered Custom Combo profiles, not a generic speed multiplier.'),
                state_offsets=OFFSETS, activation_matrix=matrix, context_cases=contexts, combat_cases=combat,
                routine_vectors=sorted(routine_vectors), recognizer_vectors=sorted(input_vectors),
                initializer_vectors=sorted(initializer_vectors),
                validation=dict(passed=True, controller_cases=153, video_fields=fields,
                                matched_routine_calls=dict(calls), active_routine_calls=dict(eligible),
                                active_contact_pause_calls=dict(active_hitpause),
                                matched_initializers=initialization_checks, matched_recognizers=input_checks),
                source_sha256=proof,
                remaining=['Import per-fighter Custom Combo special timelines, collision data and victim reaction/launch tables.',
                           'Recover and integrate normal/special cancel restrictions, move-specific movement, charge bypass and damage scaling.',
                           'Verify activation/invulnerability during attacks, guardstun, hurt, landing, simultaneous activation, Auto mode and all fighters.',
                           'Budget AVR flash/RAM, add the mode to rollback snapshots/checksums, and test resimulation before enabling gameplay.'])


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--check', action='store_true')
    args = ap.parse_args()
    if args.check:
        resource = json.loads(RESOURCE.read_text())
    else:
        assert sha(R / 'assets/Street Fighter Alpha 2 (USA).sfc') == ROM_SHA
        resource = recover()
    check_vectors(resource)
    moves = R / 'assets/custom-combo-moves.json'
    if not args.check and moves.exists():
        details = json.loads(moves.read_text())
        assert details['validation']['passed'] and not details['runtime_implemented']
        resource['move_contract'] = dict(resource=moves.relative_to(R).as_posix(), sha256=sha(moves),
                                        validation=details['validation'])
    if args.check and 'move_contract' in resource:
        assert sha(R / resource['move_contract']['resource']) == resource['move_contract']['sha256']
    if not args.check:
        RESOURCE.write_text(json.dumps(resource, indent=2) + '\n')
        (O / 'contract-checks.json').write_text(json.dumps(resource['validation'], indent=2) + '\n')
        # A readable listing with the actual M/X widths observed in execution.
        # Keep this diagnostic in build/, not in the game resource dependency.
        sys.path.insert(0, str(R / 'tools/vendor/sfa2-nochip/mos65xx-python'))
        from mos65xx import opcodes65816 as cpu
        rom = (R / 'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
        executed = {}
        for path in sorted(O.glob('contract-meter-*/code.csv')):
            for row in csv.reader(path.open()):
                pc, status = int(row[1], 16), int(row[2], 16)
                executed.setdefault((pc, status & 0x30), row)
        listing = []
        for (pc, widths), row in sorted(executed.items()):
            instruction = cpu.disassemble(rom, pc & 0x3fffff, pc, count=1,
                                          m=bool(widths & 0x20), x=bool(widths & 0x10))[0]
            listing.append(f'{pc:06X} {instruction.text} ; M/X={widths:02X} DB={row[3]}')
        (O / 'executed-activation.txt').write_text('\n'.join(listing) + '\n')
    print('PASS:', resource['validation']['controller_cases'], 'controller cases;',
          sum(resource['validation']['matched_routine_calls'].values()), 'ROM routine calls;',
          resource['validation']['matched_recognizers'], 'recognizer calls;',
          len(resource['routine_vectors']), 'retained routine vectors')


if __name__ == '__main__':
    main()
