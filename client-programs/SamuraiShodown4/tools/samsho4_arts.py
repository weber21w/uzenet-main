"""Export the remaining special moves from samsho4_specials.py captures.

Each move ("art") keeps the executed caster animation, an optional contact
animation with the victim's original path and damage fields, and an optional
projectile path. Opponents reuse their existing hit and fall animations.
"""
from collections import defaultdict
from itertools import groupby
import json, struct
import numpy as np
from samsho4_combat import FRAME_BYTES, action, long, trace, word
from samsho4_specials import CHAINS, EXPLOSION, EXTRAS, FLAMES, MOVES, cases, extra_directory, rage_directory, enraged_cases, enraged_directory

IDLE = {0, 1, 2, 4, 6, 8, 0xa, 0xc, 0xe, 0x10, 0x12, 0x14, 0x16, 0x18, 0x1a, 0x1c, 0x1d, 0x35, 0x37, 0x61, 0x138}
DOWN = {0x65, 0x67, 0x69, 0x6f}
NOISE = {b'JDG SPRK', b'JdgSpark', b'HitSpark', b'DmgVoice', b'SeDmgStp', b'Rush OBJ', b'ETC-13  ', b'ANTI SLD',
         b'DshSeStp', b'ETC-20  '}
NONE = 255
# Pixel bytes of new poses per fighter before mirroring and row sharing. The
# heaviest retained banks meet each other in one match and have least room.
ART_BUDGET = 230000
ART_BUDGETS = dict(kyoshiro=261000, gaira=252000, kazuki=370000, hanzo=300000, genjuro=575000, charlotte=400000,
                   amakusa=400000, ukyo=300000)
# Fields per effect drawing, and how many new body drawings share one.
CADENCES = ((1, 1), (2, 1), (3, 1), (4, 1), (5, 1), (6, 1), (8, 1), (6, 2), (8, 2), (12, 2), (8, 3), (12, 3), (16, 4), (24, 6), (48, 8))
FLAG = dict(air=1, overhead=2, low=4, grab=8, rage=16, explode=32, antiair=64, rush=128)
LOW = {('kyoshiro', 'ootsunami'), ('kyoshiro', 'gamajigoku')}
# Helpers drawn and struck at the caster's own body rather than thrown.
ATTACHED = {b'ZAN ZAN1', b'ZAN ZAN2', b'ZAN HEAD', b'TSUBAZAN', b'HELLFIRE', b'6REN ZAN', b'GROU JDG', b'TANG TIP', b'GAMA    '}
# Buttons that run exactly the same arcade script share one export.
ALIASES = {('kazuki', 'shakunetsukon'): 'ABCD', ('kazuki', 'daibakusatsu'): 'ABCD', ('kazuki', 'saien'): 'ABCD',
           ('kazuki', 'enmetsu'): 'BCD', ('amakusa', 'nyumetsuseyo'): 'ABC', ('gaira', 'midareuchi'): 'ABC', ('gaira', 'jishingan'): 'ABC',
           ('gaira', 'buchinomeshi'): 'ABC', ('kyoshiro', 'chikemurikuruwa'): 'ABC',
           # Rage versions that play the same actions for every button.
           ('jubei', 'nikkakuratou_rage'): 'ABC', ('kazuki', 'daibakusatsu_rage'): 'ABC', ('kyoshiro', 'kaenkyokubu_rage'): 'ABC',
           ('charlotte', 'tri_slash_rage'): 'ABC', ('hanzo', 'bakuenryu_rage'): 'ABC', ('zankuro', 'break_down_slash_rage'): 'ABC'}
COLUMN = {'623': 0, '421': 1, '236': 2, '214': 3}
MOTION = {'41236': 0, '641236': 0, '63214': 1, '4632': 2, '252': 3, '2': 6, '5': 7}
SETUP = dict(ground=0, close=0, air=1, run=2, hurt=3, rage=4, rapid=5, charge=6, explode=7, issen=8, enraged=9)
CHORD = {'A': 0, 'B': 1, 'C': 2, 'D': 3, 'AB': 4, 'AC': 5, 'BD': 6, 'ABC': 7, 'BCD': 8}
# Shots that hold the opponent rather than strike it.
SHOT_HOLDS = {('amakusa', 'tenshohouohjin')}
# Grabs start from a distance check instead of an attack box.
GRABS = {('hanzo', 'mozuotoshi'), ('hanzo', 'mozuotoshi_hayate'), ('kazuki', 'daibakusatsu'), ('kazuki', 'daibakusatsu_flame'), ('genjuro', 'shizukujin'),
         ('gaira', 'tsukamuzo'), ('gaira', 'tsukamuzo_kumitenjo')}


# Rage Explosion gauge peak by life band (life>>4), in units of 0x100, as the
# arcade reached it at life 16n+8 (build/rage probes; the ROM seeds it from
# table 0x5adc6 and fills it during the animation). It drains 0x80 a field.
EXPLOSION_GAUGE = (0x280, 0x23e, 0x21e, 0x1f6, 0x1f0, 0xb8, 0xbc, 0xb0, 0x6b, 0x6c, 0x6d, 0x6e, 0x60, 0x56, 0x50, 0x4a)
ISSEN_DAMAGE = (96, 96, 104, 104, 112, 112, 116, 116, 120, 120, 124, 124, 112, 112, 116, 116, 120, 120, 124, 124, 128, 128, 128, 128,
                132, 132, 136, 136, 140, 140, 144, 151)


# Invisible dashes that strike as soon as the target is near enough.
RUSH = {('ukyo', 'oborogatana')}


class Case:
    def __init__(self, directory, number, rows, children, raws):
        self.number = number; self.rows = rows; self.raws = raws
        self.by_tick = {r[0]: r for r in rows}
        self.children = defaultdict(list)
        self.attached = {}
        for tick, address, actor in children:
            if actor[0x10:0x18] in ATTACHED:self.attached.setdefault(tick, []).append(actor)
            if actor[0x10] and actor[0x10:0x18] not in NOISE:self.children[tick].append((address, actor))
        self.hits = [(new[0], old[1]-new[1]) for old, new in zip(rows, rows[1:]) if new[1] < old[1]]

    def run(self, start):
        fields = []
        for row in self.rows:
            if row[0] < start:continue
            if action(row[2]) in IDLE:break
            fields.append(row)
        return fields


def attack_boxes(exp, actor):
    return [b for b in exp.box_records(actor) if long(exp.p1, 0x94130+b[0]*4) & 0x80000000 and b[2:6] != b'\0\0\0\0']


def raw_of(exp, box):return word(exp.p1, 0x5c2d2+box[1]*4) & 255


def load(directory, count):
    rows = trace(directory, count); kids = defaultdict(list); raws = defaultdict(list)
    for case, tick, address, actor in struct.iter_unpack('<HHI256s', (directory/'children.bin').read_bytes()):
        kids[case].append((tick, address, actor))
    for line in (directory/'damage.txt').read_text().splitlines():
        case, pc, value, _, victim = line.split()
        if pc == '44f0e' and victim == '108612':raws[int(case)].append(int(value, 16))
    return {c: Case(directory, c, rows[c], kids[c], raws[c]) for c in rows}


# First action of each follow-up slash; the three buttons are consecutive.
CHAIN_ACTIONS = {'sanren_second': 0x1a4, 'sanren_third': 0x1a7}
# Dashes that end when the caster has passed the opponent: the slash actions.
HOMING = {('genjuro', 'sanrensatsu', 'B'): 0x1f0, ('genjuro', 'sanrensatsu', 'C'): 0x1f1,
          ('genjuro', 'sanren_second', 'B'): 0x1f3, ('genjuro', 'sanren_second', 'C'): 0x1f4}


def begin(move, case, others, button=None):
    """The first field of the move itself, after its input directions."""
    if move.setup == 'chain':
        wanted = CHAIN_ACTIONS[move.name]+'ABC'.index(button)
        return next(r[0] for r in case.rows if r[0] > 33 and action(r[2]) == wanted)
    for row in case.rows:
        if row[0] < 33:continue
        state = action(row[2])
        if state in IDLE:continue
        if move.setup == 'hurt' and (row[0] < 50 or state in range(0xa0, 0x100)):continue
        if move.setup in ('rapid', 'charge') and state < 0x130:continue
        if move.setup == 'issen' and state == 0x2df:continue  # The Explosion before it.
        return row[0]
    raise ValueError(f'{move.name}: the arcade never started the move in case {case.number}')


def helper(exp, case, tick):
    """The attached helper that currently owns an attack box, if any."""
    return next((a for a in case.attached.get(tick, ()) if attack_boxes(exp, a)), None)


def projectile(exp, case, start, finish):
    """Choose the helper actor that carries the move's attack boxes."""
    score = defaultdict(int)
    for tick in range(start, 400):
        for address, actor in case.children.get(tick, ()):
            if actor[0x10:0x18] not in ATTACHED and attack_boxes(exp, actor):score[address, actor[0x10:0x18]] += 1
    if not score:return None
    best = max(score, key=score.get)
    # A volley of numbered flames is followed from its first one.
    if best[1].startswith(b'FUDOTA'):return next(k for k in score if k[1][:7] == best[1][:7])
    return best


def lifetime(case, key, start):
    """Consecutive fields of one helper, following a reused address by tag."""
    result = []
    for tick in range(start, 400):
        actor = next((a for address, a in case.children.get(tick, ()) if (address, a[0x10:0x18]) == key), None)
        if actor is None:
            if result:break
            continue
        result.append((tick, actor))
    return result


class Arts:
    def __init__(self, exp, name, directory):
        self.exp = exp; self.name = name; self.directory = directory
        self.plan = cases(name); self.cases = load(directory, len(self.plan))
        self.index = {(m.name, b, d != 'far'): n for n, (m, b, d) in enumerate(self.plan, 1)}
        for move, button in EXTRAS.get(name, ()):
            alone = load(extra_directory(directory.parent, name, move, button), 2)
            for n, near in ((1, False), (2, True)):
                number = self.index[move, button, near]; alone[n].number = number; self.cases[number] = alone[n]
        self.main = len(self.plan)
        for (fighter, move), buttons in CHAINS.items():
            if fighter != name:continue
            found = next(m for m in MOVES[name] if m.name == move)
            for button in buttons:
                alone = load(extra_directory(directory.parent, name, move, button), 1)[1]
                self.plan = [*self.plan, (found, button, 'chain')]; number = len(self.plan)
                alone.number = number; self.cases[number] = alone; self.index[move, button, True] = number
        # The Rage Explosion and Issen: far and near cases of each, captured together.
        rage = load(rage_directory(directory.parent, name), 4)
        for n, (found, near) in enumerate(((m, d) for m in EXPLOSION for d in (False, True)), 1):
            if not near:self.plan = [*self.plan, (found, found.buttons[0], 'far')]
            else:self.plan = [*self.plan, (found, found.buttons[0], 'gap35')]
            number = len(self.plan); rage[n].number = number; self.cases[number] = rage[n]
            self.index[found.name, found.buttons[0], near] = number
        # Specials as a full Rage gauge plays them: far and near cases of each button.
        self.enraged = {}
        if enraged_cases(name):
            alone = load(enraged_directory(directory.parent, name), len(enraged_cases(name)))
            for n, (found, button, distance) in enumerate(enraged_cases(name), 1):
                self.plan = [*self.plan, (found, button, distance)]; number = len(self.plan)
                alone[n].number = number; self.cases[number] = alone[n]; self.enraged[n] = number
                self.index[found.name, button, distance != 'far'] = number
        self.flames = {}
        for fighter, move in FLAMES:
            if fighter != name:continue
            found = next(m for m in MOVES[name] if m.name == move)
            for n, button in enumerate(found.buttons, 1):
                alone = load(extra_directory(directory.parent, name, move, button), 2*n+2)
                for number, near in ((n+1, False), (2*n+2, True)):
                    self.plan = [*self.plan, (found, button, 'flame' if near else 'far')]; new = len(self.plan)
                    self.flames.setdefault((move, button), {})[number] = new
                    alone[number].number = new; self.cases[new] = alone[number]; self.index[move, button, near] = new
        self.rendered = {}; self.last = None; self.cadence = 1; self.snapshots = {}; self.report = {}; self.plain = {}
        pairs = [(d, r) for c in self.cases.values() if len(c.raws) == len(c.hits) for (_, d), r in zip(c.hits, c.raws) if r > 8]
        self.damage_rate = float(np.median([d/r for d, r in pairs])) if pairs else 1.0
        self.snaps(directory, {})
        for move, button in EXTRAS.get(name, ()):
            numbers = {1: self.index[move, button, False], 2: self.index[move, button, True]}
            for key in [k for k in self.snapshots if k[0] in numbers.values()]:del self.snapshots[key]
            self.snaps(extra_directory(directory.parent, name, move, button), numbers)
        for (move, button), numbers in self.flames.items():self.snaps(extra_directory(directory.parent, name, move, button), numbers, True)
        if self.enraged:self.snaps(enraged_directory(directory.parent, name), self.enraged, True)
        rage = rage_directory(directory.parent, name)
        self.snaps(rage, {n: self.index[m.name, m.buttons[0], d] for n, (m, d) in enumerate(((m, d) for m in EXPLOSION for d in (False, True)), 1)})
        for m, button, _ in self.plan[self.main:]:
            if m.setup == 'chain':self.snaps(extra_directory(directory.parent, name, m.name, button), {1: self.index[m.name, button, True]})

    def snaps(self, directory, numbers, only=False):
        data = (directory/'visual.bin').read_bytes()
        for pos in range(0, len(data), 262):
            case, tick, snapshot = struct.unpack_from('<3H', data, pos)
            if snapshot and (case in numbers or not only):self.snapshots[numbers.get(case, case), tick] = directory/f'visual-{case:02d}-{snapshot:03d}.bin'

    def own_sprite(self, raw, native, case, tick, actor):
        """A projectile's main sprite when it borrows the caster's body colors."""
        if not long(actor, 0x4e) or not word(actor, 0x5e):return None
        columns = (word(actor, 0x5e) >> 8)+1; origin = word(actor, 0x64, True)
        x = 100+word(actor, 0x2e, True)-word(case.by_tick[tick][2], 0x2e, True)+(-(origin+columns*16) if actor[0xf] & 2 else origin)
        y = 100-word(actor, 0x32, True)-word(actor, 0x66, True)
        found = [c for c in native if abs(c[2]-x) <= 4 and abs(c[3]-y) <= 4 and c[1]-c[0] == columns]
        if not found:return None
        return self.exp.neo.render(raw, transparent=True, overscan=True, native_chains=found[:1], include_palettes=set(range(0x80, 0x84)))

    def effect(self, case, tick, anchor=None):
        """Original effect art around the caster, or around its projectile."""
        key = (case.number, tick, anchor is not None)
        if key not in self.rendered:self.rendered[key] = self.render(case, tick, anchor)
        result = self.rendered[key]
        if anchor or result is None:return result
        from samsho4_visuals import descriptor, add_art
        return descriptor(add_art(self.exp, result[0]), result[1], result[2])

    def render(self, case, tick, anchor):
        path = self.snapshots.get((case.number, tick)); row = case.by_tick.get(tick)
        if path is None or row is None:return None
        from samsho4_visuals import FX_PALETTES, scene, artwork
        raw = np.fromfile(path, dtype='<u2')
        try:native, pivot, floor = scene(self.exp.neo, raw, row[2], row[3])
        except ValueError:return None
        image = self.exp.neo.render(raw, transparent=True, overscan=True, native_chains=native, include_palettes=FX_PALETTES)
        own = self.own_sprite(raw, native, case, tick, anchor) if anchor else None
        if own is not None:
            from PIL import Image
            image = Image.alpha_composite(image.convert('RGBA'), own.convert('RGBA'))
        image.paste((0, 0, 0, 0), (0, 400, 512, 512))
        if anchor:pivot += word(anchor, 0x2e, True)-word(row[2], 0x2e, True)
        box = image.getbbox()
        if not box:return None
        face = bool((anchor or row[2])[0xf] & 2)
        try:return artwork((image, image), box, pivot, floor, face, 0 if anchor else word(row[2], 0x32))
        except ValueError as error:
            self.report.setdefault('effect_errors', []).append(f'case {case.number} field {tick}: '+str(error)[:110]); return None

    def frame(self, case, row, step, phase, effects=None, event=0):
        actor = row[2]; exp = self.exp; aux = helper(exp, case, row[0])
        boxes = self.wide_phase(actor, phase & 7, aux)
        boxes = bytes((boxes[0] | event,))+boxes[1:]
        if effects is not None:
            visual = self.effect(case, effects)
            if visual:boxes = bytes((boxes[0] | 32,))+boxes[1:26]+visual+b'\xff\xff\0\0\0'
        return [self.body_pose(long(actor, 0x4e)), max(0, min(255, word(actor, 0x32, True))), step, boxes]

    def wide_phase(self, actor, phase, aux):
        try:boxes = self.exp.boxes(actor, 0, aux)
        except struct.error:boxes = self.exp.boxes(actor, 0)  # Helper beyond any usable range.
        return bytes((boxes[0] | (phase & 3) << 3 | (phase & 4) << 4,))+boxes[1:]

    def clip(self, frames):
        """Store fields; spread displacements beyond the signed byte range."""
        carry = 0; records = []
        for pose, height, dx, boxes in frames:
            carry += dx; step = max(-127, min(127, carry)); carry -= step
            records.append(struct.pack('<BHBb', 1, pose, height, step)+boxes)
        if abs(carry) > 8:self.report.setdefault('position_remainder', []).append(carry)
        # A clip holds 255 entries. Join the shortest equal drawings when a long
        # spinning move needs more; its total time and travel stay the same.
        merged = []
        for record in records:
            if merged and merged[-1][1:] == record[1:] and not record[5] & 128 and merged[-1][0] < 255:
                merged[-1] = bytes((merged[-1][0]+1,))+merged[-1][1:]
            else:merged.append(record)
        while len(merged) > 255:
            signed = lambda r:r[4]-256 if r[4] > 127 else r[4]
            best = min(range(len(merged)-1), key=lambda n:(merged[n][1:3] != merged[n+1][1:3], merged[n][5:] != merged[n+1][5:],
                                                           abs(signed(merged[n])+signed(merged[n+1])) > 100, merged[n][0]+merged[n+1][0]))
            a, b = merged[best:best+2]; keep = b if (b[5] & 128) else a
            total = round((signed(a)*a[0]+signed(b)*b[0])/(a[0]+b[0]))
            merged[best:best+2] = [bytes((a[0]+b[0],))+keep[1:4]+struct.pack('b', total)+keep[5:]]
            self.report['merged_fields'] = self.report.get('merged_fields', 0)+1
        first = len(self.exp.frames)//FRAME_BYTES
        for record in merged:self.exp.frames.extend(record)
        self.exp.clips.append((first, len(merged)))
        return len(self.exp.clips)-1-self.exp.clip_base

    def body_pose(self, pointer):
        """Retained poses are always exact; new ones may be held when space is short."""
        exp = self.exp
        try:pose = exp.pose(1, pointer)
        except ValueError as error:
            # Keep the last drawing when an extended weapon exceeds one sprite.
            if 'Missing arcade sprite' not in str(error) or self.last is None:raise
            self.report.setdefault('missing_poses', []).append(hex(pointer)); pose = self.last
        self.last = pose
        if pose < self.base or self.hold == 1:self.held = None; return pose
        if pointer not in self.kept:
            if self.held is not None and self.held[1] % self.hold:
                # Replace the skipped drawing with the one currently shown.
                self.held[1] += 1; self.kept[pointer] = self.held[0]
            else:self.kept[pointer] = pose; self.held = [pose, 1]
        pose = self.kept[pointer]
        if self.held is None:self.held = [pose, 1]
        return pose

    def body(self, case, rows, previous, other=None, phase=None, spawn=255):
        """Build the caster clip; return it with any opponent-relative jump."""
        facing = bool(rows[0][2][0xf] & 2); frames = []; warp = 0; self.held = None
        jumps = {}
        def leaps(fields):
            return [(n, word(b[2], 0x2e, True)-word(b[3], 0x2e, True), word(a[2], 0x2e, True) < word(a[3], 0x2e, True))
                    for n, (a, b) in enumerate(zip(fields, fields[1:]), 1) if abs(word(b[2], 0x2e, True)-word(a[2], 0x2e, True)) > 24]
        mine = leaps(rows); theirs = mine
        if other and all(n < len(other) for n, _, _ in mine):
            # The same field against a near target tells a teleport from a dash.
            theirs = [(n, word(other[n][2], 0x2e, True)-word(other[n][3], 0x2e, True),
                       word(other[n-1][2], 0x2e, True) < word(other[n-1][3], 0x2e, True)) for n, _, _ in mine]
        if self.chained:mine = theirs = []  # These are his own long steps.
        if len(mine) == len(theirs):
            for (n, offset, left), (_, offset2, left2) in zip(mine, theirs):
                one, two = offset if left else -offset, offset2 if left2 else -offset2
                if abs(one-two) <= 12:jumps[n] = two
                else:self.report.setdefault('self_jumps', []).append((case.number, n, one, two))
        for n, row in enumerate(rows):
            x = word(row[2], 0x2e, True); step = x-previous; previous = x; event = 0
            if n in jumps:step = 0; event = 128; warp = jumps[n]; facing = bool(row[2][0xf] & 2)
            elif warp:facing = bool(row[2][0xf] & 2)
            frames.append(self.frame(case, row, -step if facing else step, phase[n] & 7 if phase else 0,
                                     rows[n-n%self.cadence][0] if n < spawn else None, event))
        if jumps:self.report.setdefault('warps', []).append((case.number, jumps))
        return self.clip(frames), warp

    def sibling_shot(self, move):
        for m, b, d in self.plan:
            case = self.cases[self.index[m.name, b, d != 'far']]
            if m is move and len(m.buttons) > 1:
                shot = projectile(self.exp, case, 33, 0)
                if shot:return shot
        return None

    def phases(self, rows, case, shapes=False):
        """Number every separate attack window, in contact order."""
        result = []; number = -1; active = None; raws = []
        for row in rows:
            boxes = attack_boxes(self.exp, row[2]); extra = helper(self.exp, case, row[0])
            if not boxes and extra:boxes = attack_boxes(self.exp, extra)
            key = (boxes[0][0], boxes[0][1], boxes[0][2:6] if shapes else 0) if boxes and raw_of(self.exp, boxes[0]) else None
            if key and key != active:
                number += 1; raws.append(raw_of(self.exp, boxes[0]))
            active = key; result.append(max(number, 0))
        return result, raws


def drop_unused(exp, arts, mark, blob):
    """Remove drawings that the sampling above skipped, then renumber the rest."""
    base = mark.lengths['art']; first = mark.lengths['frames']; used = set(); fields = []
    for offset in range(first, len(exp.frames), FRAME_BYTES):
        fields.append((exp.frames, offset+1, 0))
        if exp.frames[offset+5] & 32:fields += [(exp.frames, offset+n, 1) for n in (31, 36)]
    for position in shot_poses(blob, exp.art_shots[mark.lengths['art_shots']:]):fields.append((blob, position, 1))
    values = []
    for data, position, effect in fields:
        value = struct.unpack_from('<H', data, position)[0]
        if effect and value == 65535:continue
        flag = value & 32768 if effect else 0; values.append((data, position, flag, value-flag)); used.add(value-flag)
    keep = [n for n in range(base, len(exp.art)) if n in used]; new = {n: base+i for i, n in enumerate(keep)}
    for data, position, flag, pose in values:struct.pack_into('<H', data, position, flag | new.get(pose, pose))
    exp.art[base:] = [exp.art[n] for n in keep]
    exp.art_ids = {k: new.get(v, v) for k, v in exp.art_ids.items() if v < base or v in new}
    exp.pose_ids = {k: new.get(v, v) for k, v in exp.pose_ids.items() if v < base or v in new}


class Mark:
    """Undo one export attempt so effects can be sampled more sparsely."""
    LISTS = ('art', 'frames', 'clips', 'art_records', 'art_blows', 'art_shots', 'box_type_records')
    MAPS = ('art_ids', 'pose_ids', 'box_types')

    def __init__(self, exp):
        exp.ensure_box_types()
        self.lengths = {n: len(getattr(exp, n)) for n in self.LISTS}; self.maps = {n: dict(getattr(exp, n)) for n in self.MAPS}

    def restore(self, exp):
        for name, length in self.lengths.items():del getattr(exp, name)[length:]
        for name, value in self.maps.items():setattr(exp, name, dict(value))


def pauses(far, near):
    """Attacker hitstop: how much longer each contact script lasts."""
    def runs(rows):return [(k, len(list(g))) for k, g in groupby(long(r[2], 0x4e) for r in rows)]
    a, b = runs(far), runs(near); extra = {}
    for (p, n), (q, m) in zip(a, b):
        if p != q:return extra, False
        if m > n:extra[p] = m-n
    return extra, len(a) == len(b)


def export_fighter(exp, name, identity, directory):
    if not hasattr(exp, 'art_records'):
        exp.art_records = []; exp.art_blows = []; exp.art_shots = []; exp.art_names = {}; exp.art_report = {}
        exp.art_paths = []; exp.art_held = []; exp.art_extra = []
    arts = Arts(exp, name, directory); exp.direct_directory = directory; exp.stable_body_palette = False
    mark = Mark(exp); base = len(exp.art)
    arts.base = base; budget = ART_BUDGETS.get(name, ART_BUDGET)
    for arts.cadence, arts.hold in CADENCES:
        mark.restore(exp); arts.kept = {}; blob = bytearray(); names = []
        for key in [k for k in arts.report if k not in ('effect_errors', 'sizes')]:del arts.report[key]
        for move in MOVES[name]:
            for button in move.buttons:
                near = arts.cases[arts.index[move.name, button, True]]
                far = arts.cases.get(arts.index.get((move.name, button, False)), near)
                # The long Explosion animations are drawn more coarsely, so that
                # they do not take room from the other moves.
                kept = arts.cadence, arts.hold
                if move.setup in ('explode', 'issen'):arts.cadence, arts.hold = max(8, arts.cadence), max(2, arts.hold)
                record, info = export_move(arts, name, move, button, far, near, blob)
                arts.cadence, arts.hold = kept
                names.append((move.name, button, len(exp.art_records))); exp.art_records.append(record)
                arts.report[f'{move.name}_{button}'] = info
        drop_unused(exp, arts, mark, blob)
        size = sum(w*h for (w, h), *_ in exp.art[base:])//2
        arts.report.setdefault('sizes', []).append((arts.cadence, arts.hold, size)); print(name, arts.cadence, arts.hold, size, flush=True)
        if size <= budget:break
    arts.report['effect_cadence'] = arts.cadence; arts.report['pose_hold'] = arts.hold; arts.report['art_bytes'] = size
    extra = []
    for move in MOVES[name]:
        if move.setup in ('chain', 'flame'):continue  # Reached only from the previous slash, or by stored flames.
        for button in ALIASES.get((name, move.name)) or move.buttons:
            number = next(n for m, b, n in names if m == move.name and (b == button or (name, move.name) in ALIASES))
            if move.setup in ('ground', 'close', 'escape30') and move.motion in COLUMN:
                row = exp.direct_lookup[identity][COLUMN[move.motion]]; row.extend([255]*(4-len(row)))
                if row[CHORD[button]] != 255:raise ValueError(f'{name} {move.name} {button} is already mapped')
                row[CHORD[button]] = -1-number
            elif move.setup == 'enraged':
                # Ahead of the plain version, which the move table reaches later. A+B in
                # Rage plays the C version, as it does out of Rage.
                if button == 'C' and len(move.buttons) > 1:extra.insert(len(extra)-2, (8+COLUMN[move.motion], CHORD['AB'], SETUP['enraged'], number))
                extra.append((8+COLUMN[move.motion], CHORD[button], SETUP['enraged'], number))
            else:
                kind = 8 if move.setup == 'run' else 4 if move.setup == 'rapid' else 5 if move.setup == 'charge' else 7 if move.setup == 'hurt' else MOTION[move.motion]
                extra.append((kind, CHORD[button], SETUP[move.setup], number))
    exp.art_extra.append(extra); exp.art_held.append(held_clips(exp, identity))
    exp.art_names[name] = names; exp.art_paths.append(bytes(blob)); exp.art_report[name] = arts.report


def held_clips(exp, identity):
    """Directory entries inside the existing knockdown: airborne, lying, landed."""
    base = exp.profiles[identity][0]; result = []
    first, count = exp.clips[base+exp.names['KNOCKDOWN']]
    frames = [exp.frames[n*FRAME_BYTES:(n+1)*FRAME_BYTES] for n in range(first, first+count)]
    down = next(n for n, f in enumerate(frames) if f[5] & 64)
    peak = max(range(down), key=lambda n:frames[n][3])
    land = next(n for n in range(peak, count) if frames[n][3] <= 1)
    for start, length in ((peak, 1), (down, 1), (land, count-land)):
        exp.clips.append((first+start, length)); result.append(len(exp.clips)-1-exp.clip_base)
    return result


def export_move(arts, name, move, button, far, near, blob):
    exp = arts.exp; start = begin(move, far, arts, button); near_start = begin(move, near, arts, button)
    if move.setup == 'rapid':
        first = action(far.by_tick[start][2]); near_start = next(r[0] for r in near.rows if action(r[2]) == first)
    whiff = far.run(start); hit_rows = near.run(near_start)
    shot = projectile(exp, far, start, start+len(whiff)) or projectile(exp, near, near_start, 0) or arts.sibling_shot(move)
    if move.setup in ('explode', 'issen'):shot = None  # Only aura helpers.
    # Discard contacts by the normals that start a mash move or an exchange.
    # Throws bypass the strike table, so their raw value comes from the damage.
    hits = [h for h in near.hits if h[0] >= near_start+2*(move.setup == 'rapid')]; scale = arts.damage_rate
    raws = near.raws if len(near.raws) == len(near.hits) else [0]*len(near.hits)
    known = [r for r in near.raws if r]
    if len(known) == len(near.hits):raws = known
    elif known:raws = raws[:-1]+known[-1:]
    raws = [raw or max(1, min(126, round(drop/scale))) for raw, (_, drop) in zip(raws, near.hits)][len(near.hits)-len(hits):]
    info = dict(start=start, fields=len(whiff), contact_fields=len(hit_rows), hits=hits, raw=raws,
                actions=[f'{k:x}' for k, _ in groupby(action(r[2]) for r in whiff)], projectile=shot[1].decode() if shot else None)
    phase, window_raws = arts.phases(whiff, far)
    if not shot and len(window_raws) < len(hits):
        # Equal boxes that only change shape can still be separate strikes.
        other = arts.phases(whiff, far, True)
        if len(other[1]) >= len(hits):phase, window_raws = other
    flight = lifetime(far, shot, start) if shot else []
    spawn = flight[0][0]-start if flight else 255; source = far
    if shot and not flight:
        # The helper slot was reused; borrow the same flight from another button.
        mine = lifetime(near, shot, near_start); spawn = mine[0][0]-near_start if mine else 255
        for m, b, d in arts.plan:
            case = arts.cases[arts.index[m.name, b, d != 'far']]
            if m is not move or d != 'far' or flight:continue
            key = next((k for t in range(start, 400) for k, _ in [((a, x[0x10:0x18]), x) for a, x in case.children.get(t, ())] if k[1] == shot[1]), None)
            if key:
                flight = lifetime(case, key, start); source = case
                if spawn == 255:spawn = flight[0][0]-start
    arts.chained = move.setup == 'chain'
    exp.direct_directory = extra_directory(arts.directory.parent, name, move.name, button) if move.setup in ('chain', 'flame') else arts.directory
    previous = word(whiff[0][2], 0x2e, True); before = far.by_tick.get(start-1)
    if before and abs(word(before[2], 0x2e, True)-previous) < 24:previous = word(before[2], 0x2e, True)
    shared = arts.plain.get(move.name.removesuffix('_flame')) if move.name == 'daibakusatsu_flame' else None
    main, warp = shared or arts.body(far, whiff, previous, hit_rows if near is not far else None, phase, spawn)
    arts.plain[move.name] = main, warp
    # Contact damage in contact order. The ROM's own hit trace is authoritative.
    extra, same = pauses(whiff, hit_rows)
    grab = (name, move.name) in GRABS
    blows = []; contact = 65535; track = 65535; track_length = 0
    hit_ticks = [t for t, _ in hits]; scored = list(raws)
    body_hit = bool(window_raws) and not shot
    diverges = bool(hit_ticks) and not shot and (not same or (name, move.name) in RUSH)
    if name == 'kyoshiro' and move.name == 'gamajigoku':diverges = True
    # Amakusa's orb holds the opponent, lifts it and lets it fall: the contact
    # animation starts where the orb touches (Ss4ShotHold).
    if (name, move.name) in SHOT_HOLDS and hit_ticks:diverges = True
    # The next slash is spaced for the long stagger each of these causes.
    if name == 'genjuro' and move.name.startswith('sanren'):diverges = True
    if not hit_ticks and not shot and not body_hit:info['no_damage'] = True
    branch_tick = None
    if grab or diverges:
        # The branch starts where the contact animation leaves the whiff.
        victim_start = next((r[0] for r in near.rows if r[0] >= near_start and action(r[3]) not in IDLE), hit_ticks[0]) if move.setup != 'rapid' else hit_ticks[0]
        if arts.chained:victim_start = next(r[0] for r in hit_rows if attack_boxes(exp, r[2]))+1  # Still staggering.
        branch_tick = victim_start
        last = hit_ticks[-1]
        rows = [r for r in hit_rows if r[0] >= branch_tick]
        contact, _ = arts.body(near, rows, word(near.by_tick[branch_tick-1][2], 0x2e, True))
        # Follow the victim until it lands, recovers or the caster is done.
        while last+1 in near.by_tick and last-branch_tick < 400:
            state = action(near.by_tick[last+1][3])
            if state in IDLE or state in DOWN:break
            last += 1
        path = bytearray(); events = {t: n for n, t in enumerate(hit_ticks)}
        for tick in range(branch_tick, last+1):
            row = near.by_tick[tick]; gap = word(row[3], 0x2e, True)-word(row[2], 0x2e, True)
            if near.by_tick[branch_tick][2][0xf] & 2:gap = -gap
            state = action(row[3]); height = max(0, min(255, word(row[3], 0x32, True)))
            kind = 2 if state in DOWN else 1 if height > 4 else 0
            path += struct.pack('<hBB', gap, height, kind << 5 | (events[tick]+1 if tick in events else 0))
        if len(hit_ticks) > 31:raise ValueError('Too many contact events')
        while len(blob) % 4:blob.append(0)
        track = len(blob); blob += path; track_length = last-branch_tick+1
        info.update(branch=branch_tick-near_start, track=track_length)
    damaging = hit_ticks and scored
    if damaging and len(scored) != len(hit_ticks):scored = (scored+[scored[-1]]*len(hit_ticks))[:len(hit_ticks)]
    if not scored:scored = list(window_raws)
    if not scored and shot:scored = [raw_of(exp, attack_boxes(exp, a)[0]) for _, a in flight if attack_boxes(exp, a)][:1]
    if not (grab or diverges or shot) and len(window_raws) > len(scored):
        info['windows'] = window_raws
        if len(hit_ticks) < len(window_raws):scored = scored+window_raws[len(scored):]
    for n, raw in enumerate(scored):
        tick = hit_ticks[n] if n < len(hit_ticks) else None; kind = 0; pause = 8
        if tick is not None:
            later = [action(r[3]) for r in near.rows if tick <= r[0] < (hit_ticks[n+1] if n+1 < len(hit_ticks) else 400)]
            high = max(word(r[3], 0x32, True) for r in near.rows if tick <= r[0] < (hit_ticks[n+1] if n+1 < len(hit_ticks) else 400))
            falls = any(s in DOWN for s in later) or high > 8
            if falls:kind = 128 | (1 if high > 8 else 0)
            else:kind = 0 if raw < 12 else 1 if raw < 22 else 2
            pointer = long(near.by_tick[tick][2], 0x4e); pause = min(40, extra.get(pointer, 0))
            if pause == 0 and not shot and not branch_tick:pause = min(40, extra.get(long(near.by_tick[tick-1][2], 0x4e), 0))
        elif n == len(scored)-1:kind = 128
        blows.append((raw, 0 if branch_tick else pause, kind))
    first = len(exp.art_blows); exp.art_blows.extend(blows)
    shot_id = NONE
    if shot:
        shot_id = len(exp.art_shots); exp.art_shots.append(export_shot(arts, name, move, source, far, near, flight, shot, whiff, blob, info, first, len(blows)))
    if (name, move.name) == ('kazuki', 'saien'):shot_id = len(exp.art_shots); exp.art_shots.append(export_stock(arts, blob)); spawn = 255
    flags = FLAG['low'] if (name, move.name) in LOW else FLAG['overhead'] if move.setup == 'air' else 0
    if warp:info['warp'] = warp
    if move.setup == 'air':flags |= FLAG['air']
    if move.setup == 'rage':flags |= FLAG['rage']
    # The Explosion, and Issen: a Rage move that needs the Explosion.
    if move.setup in ('explode', 'issen'):flags |= FLAG['explode']
    if move.setup == 'issen':flags |= FLAG['rage']
    if grab:flags |= FLAG['grab']
    if move.setup == 'escape30':flags |= FLAG['antiair']
    rush = (name, move.name) in RUSH
    if rush:flags |= FLAG['rush']
    grab_at = (branch_tick-near_start) if grab or rush else 255
    info['blows'] = blows; reach = min(255, move.gap(0)+45)
    if (name, move.name) in (('genjuro', 'sanrensatsu'), ('genjuro', 'sanren_second')):
        # A follow-up leaves 20 fields after the connection, hitstop included.
        reach = next(n for n, r in enumerate(whiff) if attack_boxes(exp, r[2]) or helper(exp, far, r[0]))+21
        slash = HOMING.get((name, move.name, button))
        if slash:grab_at = next(n for n, r in enumerate(whiff) if action(r[2]) == slash)
        info.update(ready=reach, dash=grab_at)
    # Arcade pushback ends long routines early, so cap the linked hits as traced.
    limit = min(63, len(hits)) if hits and not shot and contact == 65535 else 63
    if limit != 63 and limit < len(window_raws):info['limit'] = limit
    return (main, contact, track, track_length, first, warp, shot_id, max(1, min(spawn, 255)), flags, min(grab_at, 255),
            reach, limit), info


def striking(exp, case, tick):
    """Every free helper of one field that carries an attack box."""
    return {(address, actor[0x10:0x18]): actor for address, actor in case.children.get(tick, ())
            if actor[0x10:0x18] not in ATTACHED and attack_boxes(exp, actor)}


def export_shot(arts, name, move, source, far, near, flight, key, whiff, blob, info, first, count):
    """One record per projectile field: art, displacement and its attack box."""
    exp = arts.exp; from samsho4_visuals import add_art
    origin = word(source.by_tick[flight[0][0] if flight else 34][2], 0x2e, True); face = bool(whiff[0][2][0xf] & 2)
    near_key = projectile(exp, near, 30, 0) or key
    contact = lifetime(near, near_key, 30); impact = []
    ticks = [t for t, _ in near.hits if t >= 30]; hit = ticks[-1] if ticks else None
    if hit:impact = [(t, a) for t, a in contact if t >= hit]
    best = {}; several = len({k for t, _ in flight for k in striking(exp, far, t)}) > 1
    def art_key(tick, actor):return (long(actor, 0x4e), tick//3 if several else 0)
    # Drawings that were off screen here may be visible in the other versions.
    others = [arts.cases[arts.index[m.name, b, d != 'far']] for m, b, d in arts.plan if m is move]
    spare = [(c, lifetime(c, projectile(exp, c, 30, 0), 30)) for c in others if c not in (source, near) and projectile(exp, c, 30, 0)]
    for case, fields in ((source, flight), (near, impact), *spare):
        for n, (tick, actor) in enumerate(fields):
            if n % arts.cadence or (case not in (source, near) and art_key(tick, actor) in best):continue
            art = arts.effect(case, tick, actor)
            if art is None:continue
            pointer = art_key(tick, actor); size = art[0][0][0]*art[0][0][1]
            if pointer not in best or size < best[pointer][0]:best[pointer] = (size, art)
    boxes = []; table = bytearray()
    # Helpers that strike once each are numbered from the foremost one back.
    ranks = {}
    for tick, _ in flight:
        live = striking(exp, far, tick)
        for k in sorted(live, key=lambda k:word(live[k], 0x2e, True)*(1 if face else -1)):ranks.setdefault(k, len(ranks))
    apart = count > 1 and len(ranks) == count
    if apart:info['separate_strikers'] = count
    def emit(fields, base, live):
        held = next((best[art_key(t, x)] for t, x in fields if art_key(t, x) in best), None); window = -1; active = None
        for n, (tick, actor) in enumerate(fields):
            art = best.get(art_key(tick, actor)) or held; pose, dx, dy = 65535, 0, 0; held = art
            if art:
                (image, dx, dy) = art[1]; pose = add_art(exp, image)
                if dy < -128:pose |= 0x8000; dy += 256
                elif dy > 127:pose |= 0x8000; dy -= 256
            x = word(actor, 0x2e, True)-base
            if face:x = -x
            index = NONE; owners = striking(exp, source, tick) if live else {}
            if apart and owners:
                key = sorted(owners, key=ranks.get)[n % len(owners)]; striker = owners[key]
            elif len(owners) > 1:
                striker = owners[sorted(owners)[n % len(owners)]]
            else:striker = actor
            attacks = attack_boxes(exp, striker) if live else []
            if attacks:
                y = word(striker, 0x32, True); side = word(striker, 0x2e, True)-word(actor, 0x2e, True)
                side = round((-side if face else side)/4)
                # One box per field: join the pieces of a multi-box projectile.
                parts = [struct.unpack('4b', b[2:6]) for b in attacks if b[:2] == attacks[0][:2]]
                left, bottom = (min(p[k] for p in parts) for k in (0, 2)); right, top = (max(p[k] for p in parts) for k in (1, 3))
                if bool(striker[0xf] & 2) != face:left, right = -right, -left
                shift = round(y/4); entry = boxes_entry(exp, striker, attacks[0], left+side, right+side, bottom+shift, top+shift)
                if entry not in boxes:boxes.append(entry)
                index = boxes.index(entry)
            # A projectile that strikes repeatedly does so once per box shape.
            if index != NONE and count > 1 and index != active:window += 1
            active = index
            number = ranks[key]|128 if apart and owners else max(window, 0)
            if timed and live and not apart:number = timed[min(n, len(timed)-1)]
            table.extend(struct.pack('<HhbbBB', pose, x, dx, dy, index, number))
    flight = flight[:250]
    # Blows after the first come at the arcade's intervals, measured from the near
    # flight's start; box changes alone miss Amakusa's Rage ghost, which keeps one.
    timed = None
    # Any shot that strikes several times does so at the arcade's intervals.
    if count > 1 and not apart and flight and contact and len(ticks) == count:
        begin = contact[0][0]; timed = [max(0, sum(t-begin <= n for t in ticks)-1) for n in range(len(flight))]
        info['timed_blows'] = [t-begin for t in ticks]
    emit(flight, origin, True)
    length = len(flight); anchor = 0
    if impact:
        anchor = word(impact[0][1], 0x2e, True); emit(impact[:60], anchor, False)
    while len(blob) % 4:blob.append(0)
    offset = len(blob); blob += table
    while len(blob) % 4:blob.append(0)
    box_offset = len(blob)
    for entry in boxes:blob += entry
    if len(boxes) > 250:raise ValueError('Too many projectile boxes')
    poses = {p for p in struct.unpack('<'+'HhbbBB'*(len(table)//8), table)[::6]} - {65535}
    info.update(flight=length, impact=len(impact[:60]), shot_poses=len(poses))
    return [offset, box_offset, first, length, min(len(impact), 60), max(count, 1)]


def export_stock(arts, blob):
    """Drawings of one, two and three stored flames, each apart, in two poses."""
    from samsho4_visuals import FX_PALETTES, add_art, artwork, scene
    table = bytearray()
    for tick in (25, 31):
        for count, button in enumerate('BCD', 1):
            case = arts.cases[arts.index['shakunetsukon_flame', button, False]]; found = []
            for near in (tick, tick-1):
                # The arcade shows the flames on alternating fields.
                raw = np.fromfile(arts.snapshots[case.number, near], dtype='<u2'); row = case.by_tick[near]
                native, pivot, floor = scene(arts.exp.neo, raw, row[2], row[3])
                image = np.array(arts.exp.neo.render(raw, transparent=True, overscan=True, native_chains=native, include_palettes=FX_PALETTES).convert('RGBA'))
                columns = np.flatnonzero(image[:, :, 3].any(axis=0))
                for part in np.split(columns, np.flatnonzero(np.diff(columns) > 4)+1) if len(columns) else ():
                    from PIL import Image
                    alone = np.zeros_like(image); alone[:, part[0]:part[-1]+1] = image[:, part[0]:part[-1]+1]; alone = Image.fromarray(alone)
                    found.append((int(part[0]), artwork((alone, alone), alone.getbbox(), pivot, floor, bool(row[2][0xf] & 2), word(row[2], 0x32))))
            if len(found) != count:raise ValueError(f'{len(found)} stored flames drawn instead of {count}')
            for _, art in sorted(found, key=lambda f:f[0]):
                image, dx, dy = art; pose = add_art(arts.exp, image)
                if dy < -128:pose |= 0x8000; dy += 256
                elif dy > 127:pose |= 0x8000; dy -= 256
                table += struct.pack('<HhbbBB', pose, 0, dx, dy, NONE, 0)
    while len(blob) % 4:blob.append(0)
    offset = len(blob); blob += table
    return [offset, len(blob), 0, len(table)//8, 0, 1]


def boxes_entry(exp, actor, box, left, right, bottom, top):
    exp.ensure_box_types(); kind, param = box[:2]
    indirect = any(long(exp.p1, base+kind*4) >> 30 == 3 for base in (0x94130, 0x94530))
    key = (kind, param, word(actor, 0x1e) if indirect else 0)
    if key not in exp.box_types:
        value = exp.box_type_value(key)
        if value not in exp.box_type_records:exp.box_type_records.append(value)
        exp.box_types[key] = exp.box_type_records.index(value)
        if len(exp.box_type_records) > 256:raise ValueError('Semantic box types exceed byte range')
    clamp = lambda v:max(-128, min(127, v))
    return bytes((exp.box_types[key],))+struct.pack('4b', *map(clamp, (left, right, bottom, top)))


def rows(values):return '{'+','.join(map(str, values))+'}'


def write_paths(exp, identity, bank):
    """Append one fighter's projectile and victim paths to its combat bank."""
    if not identity:exp.art_offsets = []
    while len(bank) % 4:bank.append(0)
    exp.art_offsets.append(len(bank)); bank.extend(exp.art_paths[identity] if identity < len(exp.art_paths) else b'')


def write_tables(exp, lines, base):
    """Emit the metadata tables. Lookup columns hold -1-n until the base is known."""
    count = len(exp.art_offsets); pad = lambda v, fill:list(v)+[fill]*(count-len(v))
    if base+len(exp.art_records) > 254:raise ValueError('Special move table exceeds byte range')
    lines.append(f'#define SS4_ART_BASE {base}')
    chain = next((n for m, b, n in exp.art_names.get('genjuro', ()) if m == 'sanrensatsu'), None)
    if chain is not None:lines.append(f'#define SS4_CHAIN_ART {chain}')
    plain = next((n for m, b, n in exp.art_names.get('kazuki', ()) if m == 'shakunetsukon'), None)
    if plain is not None:
        order = [m for m, b, n in exp.art_names['kazuki']]
        assert order[:10] == ['shakunetsukon', 'daibakusatsu', 'enmetsu', 'saien']+['shakunetsukon_flame']*3+['daibakusatsu_flame']*3
        lines.append(f'#define SS4_FLAME_ART {plain}')
    for kind, name, values in (('Ss4Art', 'arts', exp.art_records), ('Ss4Blow', 'blows', exp.art_blows), ('Ss4Shot', 'shots', exp.art_shots)):
        lines.append(f'static const {kind} ss4_{name}[] FLASH={{')
        lines.extend('    '+rows(v)+',' for v in values); lines.append('};')
    starts = [0]; table = []
    for extra in pad(exp.art_extra, []):table.extend(extra); starts.append(len(table))
    lines.append('static const uint8_t ss4_art_input_start[] FLASH='+rows(starts)+';')
    lines.append('static const uint8_t ss4_art_inputs[][4] FLASH={'+','.join(rows(v) for v in table or [(255, 0, 0, 0)])+'};')
    lines.append('static const uint32_t ss4_art_paths[] FLASH='+rows(exp.art_offsets)+';')
    # Rage Explosion length in fields by life band, and Issen damage by the
    # gauge left (ROM 0x5ae66 indexed by gauge>>12, i.e. fields>>5, at most 31).
    lines.append('static const uint16_t ss4_explosion_fields[] FLASH='+rows((v+1)*2 for v in EXPLOSION_GAUGE)+';')
    lines.append('static const uint8_t ss4_issen_damage[] FLASH='+rows(issen_damage())+';')
    # Engine buttons held by each chord of CHORD: AB, AC, BD, ABC, BCD.
    lines.append('static const uint16_t ss4_art_chords[] FLASH={0,0,0,0,3,513,258,515,770};')
    lines.append('static const uint16_t ss4_art_held[][3] FLASH={'+','.join(rows(v) for v in pad(exp.art_held, [0, 0, 0]))+'};')


def issen_damage():
    """ISSEN_DAMAGE by fields>>5, repeated to the longest Explosion."""
    count = ((max(EXPLOSION_GAUGE)+1)*2 >> 5)+1
    return ISSEN_DAMAGE+ISSEN_DAMAGE[-1:]*(count-len(ISSEN_DAMAGE))


def shot_poses(path, shot_list):
    """Byte positions of every pose field in one fighter's path blob."""
    for offset, _, _, length, impact, *_ in shot_list:
        for n in range(length+impact):yield offset+n*8


def fighter_shots(exp, identity):
    names = list(exp.art_names); ids = set()
    if identity >= len(exp.art_paths):return []
    for _, _, number in exp.art_names[names[identity]]:
        shot = exp.art_records[number][6]
        if shot != NONE:ids.add(shot)
    return [exp.art_shots[n] for n in sorted(ids)]


def path_poses(exp, identity):
    path = exp.art_paths[identity]
    values = (struct.unpack_from('<H', path, p)[0] for p in shot_poses(path, fighter_shots(exp, identity)))
    return {v & 32767 for v in values if v != 65535}


def remap_paths(exp, pose_map):
    for identity, path in enumerate(exp.art_paths):
        data = bytearray(path)
        for position in shot_poses(path, fighter_shots(exp, identity)):
            pose = struct.unpack_from('<H', data, position)[0]
            if pose != 65535:struct.pack_into('<H', data, position, pose & 32768 | pose_map[pose & 32767])
        exp.art_paths[identity] = bytes(data)
