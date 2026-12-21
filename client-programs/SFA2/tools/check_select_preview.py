"""Run linked Poses for every retained original idle tick; check its fixed pivot."""
import argparse, hashlib, json, struct
from pathlib import Path
from runtime_avr_model import RuntimeAVR

R = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--build', type=Path, required=True)
a = p.parse_args()
O = a.build.resolve()
meta = json.loads((O/'assets.json').read_text())
archive = (O/'SFA2.DAT').read_bytes()
roster = json.loads((R/'assets/fighters.json').read_text())
ram = bytearray(4*1024*1024)
for source, dest, size in meta['boot_plan']:
    ram[dest:dest+size] = archive[source:source+size]
source, dest, size = meta['archive_menu_idle'], meta['menu_idle_slot'], meta['menu_idle_bytes']
ram[dest:dest+size] = archive[source:source+size]

class Preview(RuntimeAVR):
    def service(self, name):
        if name == 'AudioRead':
            address, dest, size = self.u32(22), self.word(20), self.word(18)
            self.mem[dest:dest+size] = ram[address:address+size]
            return self.return_service()
        if name == 'BackgroundAddress':
            return self.return_service(meta['sprite_offset']+(self.r[24]-2)*25600, 32)
        if name == 'RowCamera': return self.return_service(120, 8)
        if name == 'FighterIdentity': return self.return_service(self.num('game_player'), 8)
        raise AssertionError(name)

c = Preview(O)
records, old_drift = [], []
ticks = 0
for fighter, (first, count) in enumerate(meta['menu_idle_ranges']):
    if fighter in (5, 14, 16, 17): continue
    pivots, positions, old_pivots, extents = set(), set(), set(), []
    for tick in range(count):
        c.fresh()
        c.hooks = {c.sym[n]: n for n in ('AudioRead', 'BackgroundAddress', 'RowCamera', 'FighterIdentity')}
        for name, value in [('game_menu', 1), ('game_player', fighter), ('super_bg', fighter+2),
                            ('back', 61), ('camera', 120), ('x', 94)]: c.val(name, value)
        c.put('frame_ids', struct.pack('<HH', 0x8000|first+tick, 0x8000|meta['menu_cursor_first']))
        c.put('cached_ids', b'\xff'*4)
        c.put('bounds_ids', b'\xff'*4)
        saved = c.r[:]
        c.run(c.sym['Poses'], -1)
        c.abi(saved)
        address, width, height, x, y = struct.unpack('<IBBBb', c.get('actors', 8))
        d = archive[source+(first+tick)*14:source+(first+tick+1)*14]
        dx = struct.unpack_from('b', d, 5)[0]
        assert (width, height) == tuple(d[3:5])
        pivots.add(x+width//2-dx)
        positions.add(x)
        old_pivots.add(((160-width)&~1)+width//2-dx)
        raw = ram[address:address+width*height//2]
        xs = [i*2 % width + nibble for i, byte in enumerate(raw)
              for nibble, value in ((0, byte>>4), (1, byte&15)) if value]
        assert xs
        left, right = x+min(xs), x+max(xs)
        assert left >= 100 and right < 160, (roster[fighter]['name'], tick, left, right)
        extents.append((left, right))
        ticks += 1
    assert len(pivots) == 1, (roster[fighter]['name'], 'idle pivot moves', sorted(pivots))
    if len(old_pivots) > 1: old_drift.append(roster[fighter]['name'])
    records.append(dict(fighter=roster[fighter]['name'], ticks=count, pivot=next(iter(pivots)),
                        sprite_x=sorted(positions), opaque_left=min(v[0] for v in extents),
                        opaque_right=max(v[1] for v in extents)))
assert len(records) == 14 and old_drift
report = dict(passed=True, rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),
              idle_ticks=ticks, fighters=records, previous_right_alignment_drift=old_drift,
              fixed_original_pivots=True, portrait_columns_clear=True, no_opaque_pixels_clipped=True,
              hardware_tested=False)
(O/'select-preview-checks.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report))
