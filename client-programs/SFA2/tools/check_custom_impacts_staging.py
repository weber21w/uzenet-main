"""Portable staging check for the latest Custom Combo impact captures.

This is not a runtime implementation or final retained-resource exporter.
Requires the original ROM and the three damage-* capture directories.
"""
import collections
import csv
import gzip
import hashlib
import json
import struct
from pathlib import Path

R = Path(__file__).resolve().parents[1]
O = R / 'build/custom-combo'
ROM = R / 'assets/Street Fighter Alpha 2 (USA).sfc'
rom = ROM.read_bytes()
assert hashlib.sha256(rom).hexdigest() == '910a29f834199c63c22beddc749baba746da9922196a553255deade59f4fc127'
counts = collections.Counter()
physics = collections.Counter()
proof = {}
secondary = 0

def capture_path(path):
    return path if path.exists() else path.with_suffix(path.suffix + '.gz')

def capture_open(path):
    path = capture_path(path)
    return gzip.open(path, 'rt', newline='') if path.suffix == '.gz' else path.open(newline='')

for defense in range(33):
    for base in range(128):
        assert rom[0x63695 + defense * 128 + base] == max(1, (base * (32 - defense) + 16) // 32)

for name in ('damage-main-ryu', 'damage-main-ken', 'damage-edges-ryu'):
    folder = O / name
    for part in ('plan.json', 'contacts.csv', 'damage-stages.csv', 'physics.csv'):
        p = capture_path(folder / part)
        proof[p.relative_to(R).as_posix()] = hashlib.sha256(p.read_bytes()).hexdigest()
    stages = collections.defaultdict(dict)
    for row in csv.reader(capture_open(folder / 'damage-stages.csv')):
        stages[int(row[1])][row[2]] = row
    for row in csv.reader(capture_open(folder / 'contacts.csv')):
        field, serial, owner, victim = map(int, row[:4])
        a, b, record, globals_ = map(bytes.fromhex, row[4:])
        current = stages[serial]
        hp = int.from_bytes(b[62:64], 'little')
        owner_hp = int.from_bytes(a[62:64], 'little')
        combo = b[79]
        guard = b[67] == 255
        # Counter/Auto modifiers are separate work, not silently generalized.
        assert not a[0x90] and not b[0x90] and not b[0xed] and not a[0x9a]
        assert globals_[0] == 1 and not any(globals_[1:6])
        selector = (record[22] if a[39] else record[4]) & 31
        base = rom[0x1fa0f8 + selector * 32 + globals_[6]]
        r1 = int(current['c0a6d4'][3]) & 31
        variance = rom[0x62d55 + record[11 if owner_hp < 48 else 10] * 32 + r1]
        base = (base + variance) & 255
        if base & 128:
            damage = 1
            counts['negative_base_fallback'] += 1
        else:
            base = min(base, 127)
            damage = None
            if guard:
                if not record[16]:
                    damage = 0
                    counts['nonchip_blocks'] += 1
                else:
                    base = (base + 7) // 8
            if damage is None:
                defense = rom[0x63155 + b[162] * 32 + b[199]]
                if combo >= 31:
                    defense += 31
                else:
                    offset = 128 if b[116] else 0
                    if b[116] and record[24]:
                        offset, defense = 224, 0
                    elif record[4] & 128:
                        offset += 32 + (32 if record[4] & 64 else 0)
                    table = 0x658ab + (64 if record[19] else 0) if offset == 128 else 0x657ab + offset
                    defense += rom[table + combo]
                if hp < 48:
                    r2 = int(current['c0a876'][3]) & 31
                    defense += rom[0x633f5 + b[162] * 32 + r2]
                damage = rom[0x63695 + min(32, defense) * 128 + base]
        actual = hp - int(current['c0a917'][3]) if 'c0a917' in current else (1 if 'c0a949' in current else 0)
        assert damage == actual, (name, field, serial, damage, actual)
        counts['contacts'] += 1
        counts['custom' if a[39] else 'ordinary'] += 1
        counts['guard' if guard else 'hit'] += 1

    for row in csv.reader(capture_open(folder / 'physics.csv')):
        field, pc, actor, raw_before, raw_after = row
        b, a = bytes.fromhex(raw_before), bytes.fromhex(raw_after)
        vx, vy, ax, ay = struct.unpack_from('<hhhh', b, 50)
        actual = list(struct.unpack_from('<hhhh', a, 50))
        custom, index = bool(b[116]), b[69] & 63
        if pc == 'c1ef44':
            x = (int.from_bytes(b[8:11], 'little') + vx) & 0xffffff
            y = int.from_bytes(b[11:14], 'little')
            if vy > 0:
                y = (y & 0xff0000) | max(0, (y & 65535) - vy)
            elif vy < 0:
                y = (y - vy) & 0xffffff
            assert a[8:14] == x.to_bytes(3, 'little') + y.to_bytes(3, 'little'), (name, field, pc)
            signed = lambda n: (n + 32768) % 65536 - 32768
            assert actual == [signed(vx + ax), signed(vy + ay), ax, ay], (name, field, pc)
        else:
            assert rom[0x1fa0e3 + b[162]] == 0  # Ordinary Ryu/Ken weight class.
            if pc == 'c1fb54':
                table = (0x1faf1c if b[78] >= 2 else 0x1fadfc) if custom else 0x1fa8bc
                secondary += int(custom and b[78] >= 2)
                table += index * 8
            else:
                assert pc == 'c1fbd6'
                table = 0x1fab5c + (0 if custom else index * 8)
            tvx, tax, tvy, tay = struct.unpack_from('<hhhh', rom, table)
            if not b[37]:
                tvx, tax = -tvx, -tax
            assert actual == [tvx, tvy, tax, tay], (name, field, pc, custom, index)
            assert a[8:14] == b[8:14]
        physics[pc + (':custom' if custom else ':ordinary')] += 1

assert counts['contacts'] == 183 and secondary == 6 and sum(physics.values()) == 7771
result = dict(passed=True, runtime_implemented=False, controller_and_seeded_cases=136,
              contacts=dict(counts), physics_calls=dict(physics), secondary_custom_launches=secondary,
              damage_table_entries=4224, source_rom_sha256=hashlib.sha256(rom).hexdigest(), source_sha256=proof,
              limitations=['Ryu/Ken, default damage setting, ordinary weight class; counter/Auto modifiers excluded.',
                           'Not yet exported to a capture-independent gameplay resource or integrated into the runtime.',
                           'Reaction animation selectors/poses still need a full export/check across these captures.'])
(O / 'impact-staging-checks.json').write_text(json.dumps(result, indent=2) + '\n')
print('PASS:', counts['contacts'], 'damage contacts;', sum(physics.values()), 'physics calls;', secondary, 'secondary CC launches; 4224 damage-table entries')
