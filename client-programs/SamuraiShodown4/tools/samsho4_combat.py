"""Export executed MVS clips and the ROM box records referenced by each field."""
from pathlib import Path
from collections import Counter, defaultdict
from itertools import groupby
import json
import struct

from samsho4_special_commands import DIRECT, DIRECT_ALIASES, RISING, MOTIONS, direct_cases

import numpy as np
from PIL import Image

POSTURES = ("near", "far", "low", "air")
MOVES = (0xa0, 0xa2, 0xa4, 0xac, 0xa1, 0xa3, 0xa5, 0xac,
         0xa6, 0xa8, 0xaa, 0xae, 0xb6, 0xb7, 0xb8, 0xbd)
# Zankuro uses the same standing slash actions at both distances.
ZANKURO_MOVES = MOVES[:4] * 2 + MOVES[8:]
MAX_BOXES = 5
FRAME_BYTES = 41
STORED_FRAME_BYTES = 8
SYSTEM_PLAN=','.join([f'5:BC:{distance}:{setup}' for distance,setup in
    (('far','ground'),('near','ground'),('near','guard'),('near','standguard'))]+
    [f'{motion}:D:{distance}:ground' for motion in ('6','1','3') for distance in ('far','near')]+
    [f'{motion}:C:near:close' for motion in ('6','4')])
SYSTEM_GUARD_PLAN=','.join(f'{motion}:D:near:{setup}' for motion in ('6','1','3') for setup in ('guard','standguard'))


def pack_combat_records(frames, clips, clip_bases):
    """Share exact collision lists while keeping each clip's frame headers contiguous."""
    frame_starts = [clips[base][0] for base in clip_bases]
    frame_ends = frame_starts[1:] + [len(frames) // FRAME_BYTES]
    clip_ends = clip_bases[1:] + [len(clips)]
    packed, starts, descriptors, report = bytearray(), [], [], []
    # Clip streams and collision lists have independent address ranges. Keep
    # compact 16-bit collision offsets while allowing larger frame banks.
    pool_base=(max((ce-cb)*4+(fe-fb)*STORED_FRAME_BYTES for fb,fe,cb,ce in zip(frame_starts,frame_ends,clip_bases,clip_ends))+3)&~3
    for first, end, base, clip_end in zip(frame_starts, frame_ends, clip_bases, clip_ends):
        if clip_end-base>65535:raise ValueError('Fighter exceeds directory index range')
        directory_bytes=(clip_end-base)*4
        headers = bytearray((end-first) * STORED_FRAME_BYTES)
        boxes, locations = bytearray(), {}
        for number in range(first, end):
            frame = frames[number*FRAME_BYTES:(number+1)*FRAME_BYTES]
            count = frame[5] & 7
            if count > MAX_BOXES:
                raise ValueError("Invalid box count in combat frame")
            key = bytes(frame[6:6+count*5]) + (bytes(frame[31:41]) if frame[5]&32 else b"")
            if key not in locations:
                locations[key] = len(boxes)
                boxes.extend(key)
            offset = locations[key]
            record = (number-first) * STORED_FRAME_BYTES
            headers[record:record+STORED_FRAME_BYTES] = frame[:6] + struct.pack("<H", offset)
        if len(boxes)>65535:raise ValueError('Collision pool exceeds 16-bit offsets')
        # Validate every header and collision byte against its expanded source.
        local_descriptors=[((start-first)*STORED_FRAME_BYTES+directory_bytes,count)
                           for start,count in clips[base:clip_end]]
        directory=b''.join(offset.to_bytes(3,'little')+bytes([count]) for offset,count in local_descriptors)
        bank=(directory+headers).ljust(pool_base,b'\0')+boxes
        for number in range(first, end):
            record = directory_bytes + (number-first) * STORED_FRAME_BYTES
            header = bank[record:record+STORED_FRAME_BYTES]
            offset = struct.unpack_from("<H", header, 6)[0]
            count = header[5] & 7
            restored = header[:6] + bank[pool_base+offset:pool_base+offset+count*5].ljust(MAX_BOXES*5, b"\0")
            restored += bank[pool_base+offset+count*5:pool_base+offset+count*5+10] if header[5]&32 else bytes(10)
            if restored != frames[number*FRAME_BYTES:(number+1)*FRAME_BYTES]:
                raise ValueError("Combat packing changed an arcade frame")
        starts.append(len(packed))
        packed.extend(bank)
        for index,entry in enumerate(local_descriptors):
            assert (int.from_bytes(bank[index*4:index*4+3],'little'),bank[index*4+3])==entry
        descriptors.extend(local_descriptors)
        report.append(dict(frames=end-first, expanded_bytes=(end-first)*FRAME_BYTES,
                           packed_bytes=len(bank), unique_box_lists=len(locations),
                           clips=clip_end-base,clip_directory_bytes=directory_bytes,box_pool_offset=pool_base))
    return packed, starts, descriptors, report


def pack_impact_records(impacts):
    """Share single-phase normals without changing any of the three lookups."""
    records=[];indices=[];singles={};triples={}
    for first in range(0,len(impacts),3):
        group=tuple(impacts[first:first+3])
        if len(group)!=3:raise ValueError('Incomplete impact phases')
        if group[0]==group[1]==group[2]:
            if group[0] not in singles:
                singles[group[0]]=len(records);records.append(group[0])
            indices.append(singles[group[0]]|0x8000)
        else:
            if group not in triples:
                triples[group]=len(records)
                for row in group:
                    singles.setdefault(row,len(records));records.append(row)
            indices.append(triples[group])
    assert len(records)<32768
    for move,index in enumerate(indices):
        for phase in range(3):
            actual=records[(index&32767)+(0 if index&32768 else phase)]
            if actual!=impacts[move*3+phase]:raise ValueError('Impact packing changed damage or reactions')
    packed=[]
    for raw,pause,hit,guard,rebound,guard_pause,fall in records:
        assert 0<=raw<128 and fall in (0,1)
        packed.append((raw|(fall<<7),pause,hit,guard,rebound,guard_pause))
    for move,index in enumerate(indices):
        for phase in range(3):
            row=packed[(index&32767)+(0 if index&32768 else phase)]
            restored=(row[0]&127,*row[1:],row[0]>>7)
            assert restored==impacts[move*3+phase]
    return packed,indices,dict(passed=True,lookups_checked=len(impacts),original_bytes=len(impacts)*7,
                               packed_bytes=len(packed)*6+len(indices)*2,knockdown_flag_bytes_saved=len(packed))


def word(actor, offset, signed=False):
    return int.from_bytes(actor[offset:offset + 2], "big", signed=signed)


def long(actor, offset):
    return int.from_bytes(actor[offset:offset + 4], "big")


def action(actor):
    return word(actor, 0x22)


def trace(directory, expected=66):
    data = (directory / "combat.bin").read_bytes()
    if len(data) % 520:
        raise ValueError("Truncated MVS combat trace")
    cases = defaultdict(list)
    for offset in range(0, len(data), 520):
        case, tick, _, health = struct.unpack_from("<4H", data, offset)
        p1 = data[offset + 8:offset + 264]
        p2 = data[offset + 264:offset + 520]
        cases[case].append((tick, health, p1, p2))
    if len(cases) != expected:
        raise ValueError(f"Expected {expected} MVS combat cases, got {len(cases)}")
    return cases


def damage_scale(value, percent):
    # The M68K truncates the 8.8 fraction before applying the percentage.
    return ((value * 256 // 100) * percent) >> 8


def damage_reference(directory, cases, rom, fighter=0):
    constants = {name: word(rom, address + stride * fighter) for name, address, stride in (
        ("OFFENSE", 0x5c83c, 4), ("DEFENSE", 0x5c8cc, 4), ("RAGE_BONUS", 0x5c914, 4),
        ("RAGE_GAIN", 0x5cbd0, 2), ("RAGE_DURATION", 0x5ab34, 2),
        ("COUNTER_BASE", 0x5cafc, 0),
    )}
    constants["RAGE_CAP"] = 0x4000
    health_bonus = [word(rom, 0x5cc18 + 2 * i, signed=True) for i in range(64)]
    random_table = (directory / "bios-random.bin").read_bytes()
    if len(random_table) != 256:
        raise ValueError("Missing MVS BIOS random table")

    # Only Haohmaru's runtime uses the dedicated anti-air fixture's damage.
    # Nakoruru's neutral jump slash already records her airborne hit reaction.
    base_cases = tuple(range(17, 33)) if fighter == 1 else (*range(17, 33), 46)
    modifier_cases = range(50, 66)
    damage_cases = (*base_cases, *modifier_cases)
    stages = defaultdict(list)
    for line in (directory / "damage.txt").read_text().splitlines():
        case, pc, value, percent, victim = line.split()
        case, pc = int(case), int(pc, 16)
        if case in damage_cases and int(victim, 16) == 0x108612:
            if pc == 0x44f0e:
                stages[case].append({})
            stages[case][-1][pc] = (int(value, 16), int(percent, 16))

    hits = {}
    modifiers = []
    modes = ("rage", "low_health", "counter", "rage_counter")
    for case in damage_cases:
        mode = modes[(case - 50) // 4] if case >= 50 else "base"
        hp = (80 if fighter not in (0, 7) else 48) if mode == "low_health" else 252
        offense = constants["OFFENSE"]
        if mode in ("rage", "rage_counter"):
            offense += constants["RAGE_BONUS"]
        hits[case] = []
        contacts = [row for previous, row in zip(cases[case], cases[case][1:]) if row[1] < previous[1]]
        if len(stages[case]) != len(contacts) or (not contacts and mode not in ("counter", "rage_counter")):
            raise ValueError(f"MVS damage trace does not match health changes in case {case}")
        for (tick, observed_hp, actor, _), stage in zip(contacts, stages[case]):
            raw = stage[0x44f0e][0]
            attack = max(1, damage_scale(raw, offense))
            defense = constants["DEFENSE"] + health_bonus[hp >> 2]
            defended = damage_scale(attack, defense)
            damage = max(1, defended)
            counter = None
            if 0x45238 in stage:
                counter = stage[0x45238][1]
                scaled = damage_scale(damage, counter)
                if not (0 <= counter - constants["COUNTER_BASE"] <= 15
                        and stage[0x45238][0] == scaled):
                    raise ValueError(f"MVS counter damage diverged in case {case}")
                damage = max(1, scaled)
            if (stage[0x45046] != (attack, offense) or stage[0x450f4] != (defended, defense) or
                    stage[0x4530a][0] != damage or hp - observed_hp != damage):
                raise ValueError(f"MVS damage diverged in case {case}: {damage}, {hp - observed_hp}, {stage}")
            hits[case].append(dict(tick=tick, pointer=long(actor, 0x4e), raw_damage=raw, hp=hp,
                                   offense_percent=offense, offense_damage=attack, defense_percent=defense,
                                   defense_damage=defended, counter_percent=counter, damage=damage))
            hp = observed_hp
        if case >= 50:
            modifiers.append(dict(mode=mode, button="ABCD"[(case - 50) % 4], hp=hits[case][0]["hp"] if contacts else hp,
                                  damage=sum(hit["damage"] for hit in hits[case]), hits=hits[case],
                                  counter_percent=next((hit["counter_percent"] for hit in hits[case]
                                                        if hit["counter_percent"] is not None), None)))
    # Jubei can lose the startup exchange without landing a counter himself.
    if fighter in (0, 7, 16) and any(not any(row["mode"] == mode and row["counter_percent"] for row in modifiers)
           for mode in ("counter", "rage_counter")):
        raise ValueError("No counter damage stages in MVS reference")
    return hits, constants, health_bonus, random_table, modifiers


def clip(samples, side, allowed, after=0):
    fields = [row[side + 1] for row in samples if row[0] >= after]
    for valid, rows in groupby(fields, key=lambda actor: action(actor) in allowed):
        if valid:
            return list(rows)
    raise ValueError(f"Missing P{side} actions {sorted(allowed)} after field {after}")


def clean_cycle(fields):
    runs = []
    for _, run in groupby(fields, key=lambda actor: long(actor, 0x4e)):
        runs.append(list(run))
    if len(runs) < 2:
        return fields
    first = long(runs[1][0], 0x4e)
    end = next((i for i in range(2, len(runs)) if long(runs[i][0], 0x4e) == first), len(runs))
    return [actor for run in runs[1:end] for actor in run]


def _draw_pose(neo, source, side, palette_source, stable_palette=False, objects=()):
    key = source.with_suffix("")
    actor = key.with_suffix(".actor").read_bytes()
    # Basara's shaded jump poses use a second palette pair for each side.
    extra_palettes = word(actor, 0x1e) == 8
    raw = np.fromfile(source, dtype="<u2")
    if stable_palette:
        # Mixed reaction captures contain the attacker's P1 colors. Ordinary
        # body poses must always use the selected defender's costume pair.
        for bank in (0x80,0xa0):
            start=bank*16;length=(8 if extra_palettes else 4)*16
            raw[start:start+length]=palette_source[start:start+length]
    if word(actor, 0x1e) == 13:
        # The boss fixture overrides Haohmaru's identity during initialization.
        # Its palette loader still installs Haohmaru's costume. Read both real
        # Zankuro costumes from the arcade program's palette table instead.
        raw[0x800:0x820] = neo.zankuro_palettes[:32]
        raw[0xa00:0xa20] = neo.zankuro_palettes[32:]
    # Hitstop snapshots sometimes contain the same solid-red value in every
    # fighter color. Render the sprite strips with their stable costume banks.
    for bank in (0x80, 0xa0):
        for number in range(bank, bank + (8 if extra_palettes else 4)):
            start = number * 16
            colors = raw[start + 1:start + 16]
            if colors[0] == 0x4f00 and np.all(colors == colors[0]):
                raw[start:start + 16] = palette_source[start:start + 16]
    sprites = raw[4096:].reshape(382, 67)
    palette = 0x80 if side == 1 else 0xa0
    palette_count = 8 if extra_palettes else 4
    banks = sprites[:, 4::2] >> 8
    body_tiles = ((sprites[:, 3::2] != 0) &
                  (banks >= palette) & (banks < palette + palette_count))
    roots = np.flatnonzero((sprites[:, 1] & 64) == 0)
    chains = []
    for first, stop in zip(roots, (*roots[1:], len(sprites))):
        zoom, vertical, horizontal = map(int, sprites[first, :3])
        rows = vertical & 63
        if first < 111 or not rows or vertical == 0x5555:
            continue
        height = neo.native_height(zoom, rows)
        score = np.count_nonzero(body_tiles[first:stop, :(height + 15) // 16])
        if score:
            chains.append((score, int(first), int(stop), horizontal >> 7, (-(vertical >> 7)) & 511,
                           (zoom & 255) + 1, height))
    if not chains:
        return None
    # 5e is the original primary sprite dimensions (columns-1, rows-1).
    # A separate umbrella or blade can contain more colored tiles than the
    # fighter. Anchor on the primary chain so wide poses never wrap at X=0.
    shape=word(actor,0x5e);columns=(shape>>8)+1;lines=((shape&255)+1)*16
    body = max(range(len(chains)), key=lambda i: (
        chains[i][2]-chains[i][1]==columns and chains[i][6]==lines,chains[i][0]))
    _, first, stop, root_x, root_y, zoom, _ = chains[body]
    # A dropped sword keeps its fighter's palette, but is a separate actor.
    # Exclude its executed sprite root from body art; the effect lane renders
    # that exact weapon independently of jumps, turns and hurt animations.
    if objects:
        face=bool(actor[0xf]&2)
        body_x=word(actor,0x2e,True)+(-(word(actor,0x64,True)+(stop-first)*16) if face else word(actor,0x64,True))
        body_y=-word(actor,0x32,True)-word(actor,0x66,True)
        excluded=set()
        for weapon in objects:
            columns=(word(weapon,0x5e)>>8)+1
            x=word(weapon,0x2e,True)+(-(word(weapon,0x64,True)+columns*16) if weapon[0xf]&2 else word(weapon,0x64,True))-body_x
            y=-word(weapon,0x32,True)-word(weapon,0x66,True)-body_y
            distances=[(abs(round((((c[3]-root_x+256)&511)-256)*256/zoom)-x)+abs(round((((c[4]-root_y+256)&511)-256)*256/zoom)-y),c[1]) for c in chains if c[1]!=first]
            if distances:
                distance,strip=min(distances)
                if distance<=4:excluded.add(strip)
        chains=[c for c in chains if c[1] not in excluded]
        body=next(i for i,c in enumerate(chains) if c[1]==first)

    # Weapon and costume layers can start new chains next to the body. The
    # hardware stores their positions after camera zoom, relative to the body.
    start, end = body, body + 1
    while start and chains[start - 1][2] == chains[start][1] and chains[start - 1][5] == zoom:
        start -= 1
    while end < len(chains) and chains[end - 1][2] == chains[end][1] and chains[end][5] == zoom:
        end += 1
    native = []
    for _, lo, hi, x, y, _, height in chains[start:end]:
        dx = ((x - root_x + 256) & 511) - 256
        dy = ((y - root_y + 256) & 511) - 256
        native.append((lo, hi, round(dx * 256 / zoom), round(dy * 256 / zoom), height))

    # Re-render at native zoom. The script offsets describe the unscaled top
    # and left edges, independently of camera position and jump height.
    options = dict(fighter=True, side=side, overscan=True, extra_palettes=extra_palettes,
                   native_chains=native)
    image = neo.render(raw, **options)
    box = image.getbbox()
    if box is None:
        return None
    left, top, right, bottom = box
    mirrored = bool(actor[0xf] & 2)
    center = (left + right) / 2 - 96
    if mirrored:
        center = (stop - first) * 16 - center
    shift_x = word(actor, 0x64, True) + center
    shift_y = bottom - 160 - word(actor, 0x66, True)
    alternate = neo.render(raw, alternate=True, **options)
    width = (round((right - left) / 2) + 1) & ~1
    height = round((bottom - top) * 120 / 224)
    if word(actor, 0x1e) == 13 and height > 128:
        # Keep the feet and native scale when the boss's blade extends offscreen.
        top = bottom - 239
        box = (left, top, right, bottom)
        height = 128
    if width < 8 or width > 160 or height < 8 or height > 128:
        return None
    variants = []
    for color in (image, alternate):
        color = color.crop(box)
        if mirrored:
            color = color.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        variants.append(np.array(color.resize((width, height), Image.Resampling.NEAREST)))
    return ((width, height), max(-40, min(40, round(shift_x / 2))),
            max(-50, min(50, round(shift_y * 120 / 224))), variants)


_POSE_OBJECTS={}
def pose_objects(source,side):
    folder=source.parent
    if not (folder/'weapons.bin').exists():return ()
    if folder not in _POSE_OBJECTS:
        weapons=defaultdict(list)
        data=(folder/'weapons.bin').read_bytes()
        for c,t,a in struct.iter_unpack('<HH256s',data):weapons[c,t].append(a)
        result=defaultdict(list)
        for c,t,_,_,a,b in struct.iter_unpack('<HHHH256s256s',(folder/'combat.bin').read_bytes()):
            for port,body in enumerate((a,b),1):
                owned=tuple(v for v in weapons[c,t] if long(v,0xde)==(0x108412 if port==1 else 0x108612))
                if owned:result[port,body].append(owned)
        _POSE_OBJECTS[folder]=result
    choices=_POSE_OBJECTS[folder].get((side,source.with_suffix('.actor').read_bytes()),[])
    # The actor bytes include position, script cursor and timer. Repeated
    # identical fields may retain the same pose; all matching objects are
    # harmless candidates because exclusion requires the actual sprite root.
    return tuple(dict.fromkeys(v for group in choices for v in group))


def draw_pose(neo,source,side,palette_source,stable_palette=False):
    # Cache extraction by the exact snapshot, actor and palette, so a failed
    # resource assertion can resume without rendering every retained pose.
    import hashlib,pickle,inspect,os,uuid
    if not hasattr(draw_pose,'version'):
        draw_pose.version=hashlib.sha256(inspect.getsource(_draw_pose).encode()+inspect.getsource(type(neo)).encode()+b''.join(neo.sprite_rom)).digest()
    objects=pose_objects(source,side)
    signature=hashlib.sha256(draw_pose.version+source.read_bytes()+source.with_suffix('.actor').read_bytes()+palette_source.tobytes()+bytes((side,stable_palette))+b''.join(objects)).hexdigest()
    directory=Path(__file__).resolve().parents[1]/'build/pose-art-cache';directory.mkdir(exist_ok=True)
    path=directory/(signature+'.pkl')
    if path.exists():
        try:return pickle.loads(path.read_bytes())
        except (EOFError,pickle.UnpicklingError):pass
    result=_draw_pose(neo,source,side,palette_source,stable_palette,objects)
    temporary=path.with_name(path.name+f'.{uuid.uuid4().hex}.tmp');temporary.write_bytes(pickle.dumps(result));temporary.replace(path)
    return result


class Exporter:
    def __init__(self, neo, roms):
        self.neo = neo
        self.p1 = np.fromfile(roms / "222-p1.p1", dtype="<u2").byteswap().tobytes()
        self.p2 = np.fromfile(roms / "222-p2.sp2", dtype="<u2").byteswap().tobytes()
        self.art = []
        self.pose_ids = {}
        self.art_ids = {}
        self.box_types = {}
        self.frames = bytearray()
        self.clips = []
        self.names = {}
        self.report = []
        self.profiles = []
        self.impacts = []
        self.jumps = []
        self.special = {}
        self.direct = []
        self.direct_lookup = []
        self.dash_attacks = []
        self.direct_report = {}
        self.tornado = []
        self.rising_reactions = []
        self.rising_report = {}
        self.field_visuals = {}
        self.final_clips=[]
        self.finish_wait_clips=[]
        self.cut_clips=[]
        self.execution_clip=255
        self.execution_clips=[]
        self.execution_reactions=[]
        self.execution_move_masks=[[0]*13 for _ in range(13)]
        self.execution_report={}
        self.final_victories=[]
        self.final_holds=[]
        self.final_victory_after=[]

    def pose(self, side, pointer):
        key = (side, pointer, bool(getattr(self,'stable_body_palette',False)))
        if key not in self.pose_ids:
            paths = sorted(self.directory.glob(f"{side}-{pointer:08x}-*.bin"))
            candidates = [draw_pose(self.neo, path, side, self.palette_source, stable_palette=getattr(self,'stable_body_palette',False)) for path in paths]
            if not any(candidate is not None for candidate in candidates):
                candidates = [draw_pose(self.neo, path, side, self.palette_source, stable_palette=getattr(self,'stable_body_palette',False)) for path in sorted(
                    self.movement.glob(f"{side}-{pointer:08x}-*.bin"))]
            if not any(candidate is not None for candidate in candidates):
                candidates = [draw_pose(self.neo, path, side, self.palette_source, stable_palette=getattr(self,'stable_body_palette',False)) for path in sorted(
                    self.victory_directory.glob(f"{side}-{pointer:08x}-*.bin"))]
            if not any(candidate is not None for candidate in candidates):
                candidates = [draw_pose(self.neo, path, side, self.palette_source, stable_palette=getattr(self,'stable_body_palette',False)) for path in sorted(
                    self.knockdown_directory.glob(f"{side}-{pointer:08x}-*.bin"))]
            if not any(candidate is not None for candidate in candidates):
                candidates = [draw_pose(self.neo, path, side, self.palette_source, stable_palette=getattr(self,'stable_body_palette',False))
                              for directory in self.rising_directories for path in sorted(
                                  directory.glob(f"{side}-{pointer:08x}-*.bin"))]
            if not any(candidate is not None for candidate in candidates):
                candidates=[draw_pose(self.neo,path,side,self.palette_source,stable_palette=getattr(self,'stable_body_palette',False)) for path in sorted(
                    self.final_victory_directory.glob(f"{side}-{pointer:08x}-*.bin"))]
            geometry = Counter(candidate[:3] for candidate in candidates if candidate is not None)
            art = max((candidate for candidate in candidates if candidate is not None),
                      key=lambda candidate: (geometry[candidate[:3]],
                                             np.count_nonzero(candidate[3][0][:, :, 3])),
                      default=None)
            if art is None and self.direct_directory.is_dir():
                paths = sorted(self.direct_directory.glob(f"{side}-{pointer:08x}-*.bin"))
                candidates = [draw_pose(self.neo, path, side, self.palette_source, stable_palette=getattr(self,'stable_body_palette',False)) for path in paths]
                geometry = Counter(candidate[:3] for candidate in candidates if candidate is not None)
                art = max((candidate for candidate in candidates if candidate is not None),
                          key=lambda candidate: (geometry[candidate[:3]],
                                                 np.count_nonzero(candidate[3][0][:, :, 3])),
                          default=None)
                # Teleports can intentionally clear all of this actor's sprite strips.
                if art is None and paths and all(
                        self.neo.render(path, fighter=True, side=side, overscan=True).getbbox() is None
                        for path in paths):
                    blank = np.zeros((8, 8, 4), dtype=np.uint8)
                    art = ((8, 8), 0, 0, (blank, blank))
            if art is None and (pointer in (0x2ce138, 0x2ce470, 0x2cec52, 0x2ced8e) or
                                0x4022d934 <= pointer <= 0x4022db58 and paths and
                                all(self.neo.render(path, fighter=True, side=side, overscan=True).getbbox() is None
                                    for path in paths)):
                # Ukyo's dodge and Amakusa's victory hold include hidden fields.
                blank = np.zeros((8, 8, 4), dtype=np.uint8)
                art = ((8, 8), 0, 0, (blank, blank))
            if art is None:
                victory_paths = sorted(self.victory_directory.glob(f"{side}-{pointer:08x}-*.bin"))+sorted(self.final_victory_directory.glob(f"{side}-{pointer:08x}-*.bin"))
                if victory_paths and all(self.neo.render(path, fighter=True, side=side,
                                                         overscan=True).getbbox() is None
                                         for path in victory_paths):
                    blank = np.zeros((8, 8, 4), dtype=np.uint8)
                    art = ((8, 8), 0, 0, (blank, blank))
            if art is None and pointer == 0x2cddf4:
                # Both of Ukyo's jump records reference the same sprite and offsets.
                previous = 0x2cdddc
                start, match = pointer - 0x100000, previous - 0x100000
                if self.p2[start:start + 14] == self.p2[match:match + 14]:
                    self.pose_ids[key] = self.pose(side, previous)
                    return self.pose_ids[key]
            if art is None:
                for folder in getattr(self,'resource_pose_directories',[]):
                    candidates=[draw_pose(self.neo,path,side,self.palette_source,stable_palette=getattr(self,'stable_body_palette',False)) for path in sorted(folder.glob(f"{side}-{pointer:08x}-*.bin"))]
                    art=next((a for a in candidates if a is not None),None)
                    if art is not None:
                        self.resource_pose_fallbacks.append(dict(side=side,pointer=pointer,directory=str(folder)));break
            if art is None:
                raise ValueError(f"Missing arcade sprite for P{side} 0x{pointer:08x}")
            size, x, y, colors = art
            identity = (size, x, y, *(rgba.tobytes() for rgba in colors))
            if identity not in self.art_ids:
                self.art_ids[identity] = len(self.art)
                self.art.append(art)
            self.pose_ids[key] = self.art_ids[identity]
        return self.pose_ids[key]

    def box_records(self, actor):
        count = actor[0x7d] & 7
        address = long(actor, 0x7e) & 0xffffff
        bank = 2 if actor[0x4e] else 1
        offset = bank * 0x100000 + address - 0x200000
        if count and not (0x200000 <= address <= 0x2fffff - 6 * count):
            raise ValueError(f"Invalid MVS box list 0x{address:08x}")
        return [self.p2[offset + i * 6:offset + (i + 1) * 6] for i in range(count)]

    def box_type_value(self,key):
        kind,param,fighter=key
        values=[]
        for base in (0x94130,0x94530):
            value=long(self.p1,base+kind*4)
            if value&0xc0000000==0xc0000000:
                root=0x94930 if base==0x94130 else 0x952e0
                table=long(self.p1,root+fighter*4);value=long(self.p1,table+(value&65535))
            values.append(value)
        # Runtime uses kind only as the zero/nonzero body-push predicate.
        return (*values,int(7<=kind&15<=9),int(kind!=0),word(self.p1,0x5c2d2+param*4)&255)

    def ensure_box_types(self):
        if hasattr(self,'box_type_records'):return
        self.box_type_records=[];mapping={}
        for key,index in list(self.box_types.items()):
            value=self.box_type_value(key)
            if value not in self.box_type_records:self.box_type_records.append(value)
            new=self.box_type_records.index(value);mapping[index]=new;self.box_types[key]=new
        for offset in range(0,len(self.frames),FRAME_BYTES):
            for n in range(self.frames[offset+5]&7):
                pos=offset+6+n*5;self.frames[pos]=mapping[self.frames[pos]]
        self.box_type_mapping=mapping

    def boxes(self, actor, phase, auxiliary=None):
        self.ensure_box_types()
        boxes = self.box_records(actor)
        if auxiliary:
            face = bool(actor[0xf] & 2)
            dx = word(auxiliary, 0x2e, True) - word(actor, 0x2e, True)
            dy = word(auxiliary, 0x32, True) - word(actor, 0x32, True)
            dx = round(dx * (-1 if face else 1) / 4)
            dy = round(dy / 4)
            reverse = face != bool(auxiliary[0xf] & 2)
            for box in self.box_records(auxiliary):
                if not long(self.p1, 0x94130 + box[0] * 4) & 0x80000000:
                    continue
                left, right, bottom, top = struct.unpack("4b", box[2:6])
                if reverse:
                    left, right = -right, -left
                boxes.append(box[:2] + struct.pack("4b", left + dx, right + dx, bottom + dy, top + dy))
            assert len(boxes) <= 7
        if len(boxes) > MAX_BOXES:
            raise ValueError(f"Arcade frame exceeds the {MAX_BOXES}-box storage format")
        data = bytearray()
        for box in boxes:
            kind, param = box[:2]
            indirect = any(long(self.p1, base + kind * 4) >> 30 == 3
                           for base in (0x94130, 0x94530))
            key = (kind, param, word(actor, 0x1e) if indirect else 0)
            if key not in self.box_types:
                value=self.box_type_value(key)
                if value not in self.box_type_records:self.box_type_records.append(value)
                self.box_types[key]=self.box_type_records.index(value)
                if len(self.box_type_records)>256:raise ValueError('Semantic box types exceed byte range')
            data.extend((self.box_types[key], *box[2:6]))
        assert 0 <= phase < 6
        return bytes((len(boxes) | (phase & 3) << 3 | (phase & 4) << 4,)) + data.ljust(7 * 5, b"\0")

    def add(self, fields, side=1, name=None, motion=True, phases=None, auxiliary=None, origin=None, max_dx=16, events=None, deltas=None, bare=False):
        if name:
            self.names[name] = len(self.clips) - self.clip_base
        index = len(self.clips) - self.clip_base
        first = len(self.frames) // FRAME_BYTES
        chunks = []
        previous_x = word(fields[0], 0x2e, True) if origin is None else origin
        for field, actor in enumerate(fields):
            x = word(actor, 0x2e, True)
            dx = deltas[field] if deltas is not None else x - previous_x if motion else 0
            previous_x = x
            if actor[0xf] & 2:
                dx = -dx
            if not -max_dx <= dx <= max_dx:
                raise ValueError(f"Unrelated position transition in {name or index}: {dx}")
            pointer = long(actor, 0x4e)
            pose = self.pose(side, pointer)
            height = max(0, min(255, word(actor, 0x32, True)))
            child = auxiliary.get(field) if auxiliary else None
            phase = phases.get(pointer, 0) if phases else 0
            if child:
                child_pointer = long(child, 0x4e)
                phase = int(0x2d911e <= child_pointer <= 0x2d91dc or
                            0x2d8e9a <= child_pointer <= 0x2d8ec4)
            boxes = self.boxes(actor, phase, child)
            if events and field in events:
                boxes=bytes((boxes[0]|events[field],))+boxes[1:]
            if side == 1 and id(actor) in self.field_visuals:
                from samsho4_visuals import effect
                path, visual_actor, visual_victim = self.field_visuals[id(actor)]
                visual = effect(self, np.fromfile(path,dtype='<u2'), visual_actor,visual_victim)
                if visual[:2] != b'\xff\xff':
                    boxes = bytes((boxes[0]|32,))+boxes[1:26]+visual+b'\xff\xff\0\0\0'
            if action(actor) == (0x1d if bare else 0x1c) and height == 0:
                boxes = bytes((boxes[0] | 0x80,)) + boxes[1:]
            if action(actor) in ((0x66,0x68,0x6a,0x70) if bare else (0x65,0x67,0x69,0x6f)):
                boxes = bytes((boxes[0] | (0x50 if action(actor)==(0x68 if bare else 0x67) else 0x40 if action(actor)==(0x66 if bare else 0x65) else 0x80),)) + boxes[1:]
            key = struct.pack("<HBb", pose, height, dx) + boxes
            if chunks and chunks[-1][0] == key and chunks[-1][1] < 255:
                chunks[-1][1] += 1
            else:
                chunks.append([key, 1])
        for key, duration in chunks:
            self.frames.extend(bytes((duration,)) + key)
        if len(chunks) > 255:
            raise ValueError(f"Arcade clip {name or index} exceeds the byte frame count")
        self.clips.append((first, len(chunks)))
        return index

    def add_records(self, records):
        first=len(self.frames)//FRAME_BYTES;chunks=[]
        for record in records:
            key=record[1:]
            if chunks and chunks[-1][0]==key and chunks[-1][1]<255:chunks[-1][1]+=1
            else:chunks.append([key,1])
        for key,duration in chunks:self.frames.extend(bytes((duration,))+key)
        if len(chunks)>255:raise ValueError('Finishing sequence exceeds clip count')
        self.clips.append((first,len(chunks)))
        return len(self.clips)-1-self.clip_base

    def fighter(self, directory, movement, direct, name, fighter, out, tornado, dash):
        self.knockdown_directory = directory.parent / "knockdown" / name
        self.final_victory_directory=directory.parent/"final-victory"/name
        self.rising_directories = [directory.parent / "rising-reactions" / attacker / name
                                   for attacker in ("haohmaru", "genjuro")]
        self.directory = directory
        self.movement = movement
        self.direct_directory = direct
        self.victory_directory = directory.parent / "victory" / name
        self.pose_ids.clear()
        self.art_ids.clear()
        self.field_visuals.clear()
        self.clip_base = len(self.clips)
        art_base = len(self.art)
        self.names = {}
        cases = trace(directory)
        idle = long(cases[1][0][2], 0x4e)
        palettes = [np.fromfile(path, dtype="<u2", count=4096)
                    for path in sorted(directory.glob(f"1-{idle:08x}-*.bin"))]
        self.palette_source = next(palette for palette in palettes
                                   if np.unique(palette[0x801:0x810]).size > 4
                                   and np.unique(palette[0xa01:0xa10]).size > 4)
        if any(word(actor, 0x1e) != fighter for actor in cases[1][0][2:]):
            raise ValueError(f"MVS capture did not select {name} on both sides")
        hits, constants, health_bonus, random_table, modifiers = damage_reference(
            directory, cases, self.p1, fighter)
        suffix = "" if not fighter else f"-{name}"
        (out / f"damage-modifiers{suffix}.json").write_text(json.dumps(
            dict(constants=constants, counter_random=list(random_table), cases=modifiers), indent=2) + "\n")
        self.report = []
        self.add(clean_cycle(clip(cases[1], 1, {0}, 66)), name="IDLE", motion=False)
        crouch_actions = {4, 6} if fighter == 12 else {4}
        self.add(clean_cycle(clip(cases[49], 1, crouch_actions, 55 if fighter == 12 else 37)),
                 name="CROUCH", motion=False)
        jump = clip(cases[45], 1, {0x10, 0x12, 0x1c}, 26)
        self.add(jump, name="JUMP")
        self.add(clip(cases[45], 1, {0x1c}, 26), name="LAND")
        moves = trace(movement, 6 if fighter else 8)
        jump_paths = [(jump, word(jump[0], 0x2e, True))]
        movement_report = {}
        for case, move_name, actions in (
                (1, "JUMP_FORWARD", {0x14, 0x16, 0x1c}),
                (2, "JUMP_BACK", {0x18, 0x1a, 0x1c}),
                (3, "RUN", {0x35}), (3, "RUN_STOP", {0x37} if fighter == 10 else {0x138}),
                (4, "BACKHOP", {0x39}), (5, "DODGE", {0x17c}),
                (6, "BEHIND", set(range(0x174, 0x178)))):
            fields = clip(moves[case], 1, actions, 30)
            start = next(i for i, row in enumerate(moves[case]) if row[2] is fields[0])
            origin = word(moves[case][start - 1][2], 0x2e, True)
            self.add(fields, name=move_name, origin=origin)
            movement_report[move_name] = dict(fields=len(fields), distance=word(fields[-1], 0x2e, True) - origin,
                                         apex=max(word(actor, 0x32) for actor in fields))
            if case in (1, 2):
                jump_paths.append((fields, origin))
        jump_offsets, jump_lengths = [], []
        for fields, origin in jump_paths:
            jump_offsets.append(len(self.jumps))
            jump_lengths.append(len(fields))
            for actor in fields:
                x = word(actor, 0x2e, True)
                dx = 0 if fields is jump else x - origin
                self.jumps.append((word(actor, 0x32), -dx if actor[0xf] & 2 else dx))
                origin = x
        (out / f"movement-reference-{directory.name}.json").write_text(json.dumps(movement_report, indent=2) + "\n")
        for i, walk_name in ((47, "WALK_FORWARD"), (48, "WALK_BACK")):
            fields = [r[2] for r in cases[i] if 33 <= r[0] < 61]
            self.add(clean_cycle(fields), name=walk_name)
        fall = cases[29] if fighter else cases[46]
        self.add(clip(fall, 2, {0xd8, 0x1c}, 45), side=2, name="FALL")
        knockdown = clip(trace(self.knockdown_directory, 1)[1], 2, {0xfe, 0x65, 0x69}, 40)
        if not {0xfe, 0x65, 0x69} <= {action(actor) for actor in knockdown}:
            raise ValueError(f"Incomplete arcade knockdown for {name}")
        self.add(knockdown, side=2, name="KNOCKDOWN", max_dx=127)
        self.add(clip(cases[66], 2, {0x100}, 40), side=2, name="KO")
        victory = clip(trace(self.victory_directory, 1)[1], 1, {0x8a, 0x8c}, 40)
        runs = [list(rows) for _, rows in groupby(victory, key=lambda actor: long(actor, 0x4e))]
        terminal = runs.pop()
        if len(terminal) < 120 or action(terminal[0]) != 0x8c:
            raise ValueError(f"Victory capture ends before {name}'s final pose")
        sequence = [actor for run in runs for actor in run]
        first = len(self.frames)
        self.add(sequence, name="VICTORY", max_dx=127)
        records = self.frames[first:]
        self.add(terminal[-60:], name="VICTORY_HOLD", motion=False)
        (out / f"victory-reference-{name}.json").write_text(json.dumps(dict(
            fields=len(sequence), final_pointer=f"{long(terminal[0], 0x4e):08x}",
            record_start=first // FRAME_BYTES,
            poses=[struct.unpack_from("<H", records, offset + 1)[0]
                   for offset in range(0, len(records), FRAME_BYTES)],
            durations=list(records[::FRAME_BYTES]),
            final_pose=self.pose(1, long(terminal[0], 0x4e))), indent=2) + "\n")
        self.names["ATTACK"] = len(self.clips) - self.clip_base
        moveset = ZANKURO_MOVES if fighter == 13 else MOVES
        from samsho4_visuals import attach_visuals
        visuals=directory.parent/'visuals'/name
        visual_cases=trace(visuals,16)
        attach_visuals(self,visuals,cases)
        attacks = [clip(cases[i + 1], 1, {move}, 27) for i, move in enumerate(moveset)]
        for i, fields in enumerate(attacks):
            phases = {}
            if fighter:
                # Multihit normals rearm at their new damage windows.
                hit_pointers = [hit["pointer"] for hit in hits[17 + i]]
                phase = 0
                for actor in fields:
                    pointer = long(actor, 0x4e)
                    if len(hit_pointers) > phase + 1 and pointer == hit_pointers[phase + 1]:
                        phase += 1
                    phases[pointer] = phase
            self.add(fields, phases=phases, max_dx=24 if fighter == 17 else 16)
        impacts = []
        for i, move in enumerate(moveset):
            hit = cases[17 + i]
            contacts = hits[17 + i]
            health = min(row[1] for row in hit)
            if not (0 < health < 252) or min(row[1] for row in cases[i + 1]) != 252:
                raise ValueError(f"Missing distinct hit and whiff for normal {i}: {health}")
            guard_clip, rebound_clip, block_freeze = 255, 255, 0
            if i < 12:
                guard = cases[33 + i]
                guard_actions = {0x2e, 0x30}
                if fighter and i in (3, 7):
                    guard_actions = {0x28, 0x2a, 0x2b, 0x2c}
                if min(row[1] for row in guard) != 252:
                    raise ValueError(f"Unexpected arcade guard damage for normal {i}")
                guard_clip = self.add(clip(guard, 2, guard_actions, 30), side=2)
                rebound_actions = set(range(0x84, 0x8a))
                if i % 4 != 3 and any(action(row[2]) in rebound_actions for row in guard):
                    rebound_clip = self.add(clip(guard, 1, rebound_actions, 30))
                else:
                    block_freeze = max(0, len(clip(guard, 1, {move}, 30)) - len(attacks[i]))
            phase_rows = []
            for phase, contact in enumerate(contacts):
                tick = contact["tick"]
                reaction = {0xc6, 0xc8, 0xca, 0xcc, 0xce, 0xd0, 0xd8}
                reaction.update((0xda, 0xe0, 0xfe, 0x2a6))
                if fighter == 13:
                    reaction.add(0x182)
                if i >= 12:
                    reaction.add(0x1c)
                if fighter and phase + 1 < len(contacts):
                    reaction = {action(next(row[3] for row in hit if row[0] == tick))}
                victim = clip(hit, 2, reaction, tick - 1 if not phase else tick)
                hit_clip = self.add(victim, side=2)
                if len(contacts) == 1:
                    freeze = len(clip(hit, 1, {move}, 27)) - len(attacks[i])
                else:
                    pointer = contact["pointer"]
                    whiff_length = sum(long(actor, 0x4e) == pointer for actor in attacks[i])
                    freeze = sum(long(row[2], 0x4e) == pointer for row in hit) - whiff_length
                if not 0 <= freeze <= 48:
                    raise ValueError(f"Invalid hitstop for normal {i}/{phase}: {freeze}")
                knockdown = int(any(action(actor) in (0xd8, 0xda, 0xe0, 0xfe, 0x2a6) for actor in victim))
                phase_rows.append((contact["raw_damage"], freeze, hit_clip, guard_clip, rebound_clip,
                                   block_freeze, knockdown))
            if len(phase_rows) > 3:
                raise ValueError(f"Too many contacts for normal {i}")
            impacts.extend(phase_rows + [phase_rows[-1]] * (3 - len(phase_rows)))
            self.report.append(dict(posture=POSTURES[i // 4], button="ABCD"[i % 4],
                                    action=f"{move:04x}", damage=252-health,
                                    raw_damage=contacts[0]["raw_damage"], hitstop=phase_rows[0][1],
                                    whiff_fields=len(attacks[i]), reaction_fields=len(victim), contacts=contacts,
                                    frame_pointers=[f"{ptr:08x}" for ptr in dict.fromkeys(
                                        long(actor, 0x4e) for actor in attacks[i])]))
        (out / f"combat-reference{suffix}.json").write_text(json.dumps(self.report, indent=2) + "\n")
        self.profiles.append((self.clip_base, word(self.p1, 0x5ab58 + 2 * fighter),
                              hits[31 if fighter == 1 else 46][0]["raw_damage"], constants["OFFENSE"], constants["DEFENSE"],
                              constants["RAGE_BONUS"], constants["RAGE_GAIN"], constants["RAGE_DURATION"],
                              "{" + ",".join(map(str, jump_offsets)) + "}",
                              "{" + ",".join(map(str, jump_lengths)) + "}"))
        if not fighter:
            from samsho4_visuals import attach_visuals
            attach_visuals(self,directory.parent/'movement-visuals'/name,moves)
            actions = {0x197, 0x19a, 0x19d}
            whiff = clip(moves[7], 1, actions, 34)
            contact = moves[8]
            hits = [actor for (_, old, _, _), (_, hp, actor, _) in zip(contact, contact[1:]) if hp < old]
            if len(hits) != 2:
                raise ValueError("Expected two light Kogetsuzan contacts")
            pointers = [long(actor, 0x4e) for actor in hits]
            phase = 0
            phases = {}
            for actor in whiff:
                pointer = long(actor, 0x4e)
                if pointer == pointers[1]:
                    phase = 1
                phases[pointer] = phase
            self.special["HAOH_UPPERCUT"] = self.add(whiff, phases=phases)
            raw = [int(value, 16) for case, pc, value, _, _ in
                   (line.split() for line in (movement / "damage.txt").read_text().splitlines())
                   if case == "8" and pc == "44f0e"]
            for i, pointer in enumerate(pointers):
                freeze = sum(long(row[2], 0x4e) == pointer for row in contact) - sum(
                    long(actor, 0x4e) == pointer for actor in whiff)
                self.special[f"HAOH_UPPERCUT_RAW{i}"] = raw[i]
                self.special[f"HAOH_UPPERCUT_STOP{i}"] = freeze
            self.special["HAOH_UPPERCUT_HIT"] = self.add(clip(contact, 2, {0xc8}, 38), side=2)
            self.special["HAOH_UPPERCUT_FALL"] = self.add(
                clip(contact, 2, {0xfe, 0x65, 0x69}, 45), side=2)
        if not fighter:
            self.add_tornado(tornado, out)
        self.add_direct_specials(name)
        self.add_dash_attacks(dash, name)
        self.add_rising_reactions(name, fighter)
        final_rows=trace(self.final_victory_directory,1)[1]
        death=next(n[0] for o,n in zip(final_rows,final_rows[1:]) if n[0]>700 and o[1]>0 and n[1]==0)
        victory=clip(final_rows,1,{0x8a,0x2eb,0x90,0x92},death)
        runs=[list(rows) for _,rows in groupby(victory,key=lambda actor:long(actor,0x4e))]
        terminal=runs.pop()
        if len(terminal)<120 or action(terminal[0]) not in (0x90,0x92):raise ValueError(f'Incomplete final victory {name}')
        sequence=[actor for run in runs for actor in run]
        begin=len(self.frames)
        self.final_victories.append(self.add(sequence,max_dx=127))
        records=self.frames[begin:]
        self.final_holds.append(self.add(terminal[-60:],motion=False))
        (out/f'final-victory-reference-{name}.json').write_text(json.dumps(dict(
            fields=len(sequence),start=next(t for t,_,a,b in final_rows if a is sequence[0]),
            hold=next(t for t,_,a,b in final_rows if a is terminal[0]),
            poses=[struct.unpack_from('<H',records,o+1)[0] for o in range(0,len(records),FRAME_BYTES)],
            durations=list(records[::FRAME_BYTES]),final_pose=self.pose(1,long(terminal[0],0x4e))),indent=2)+'\n')
        from samsho4_visuals import finishing_clip
        final_dir=directory.parent/'finishes'/('air' if fighter==13 else 'C' if not fighter else 'D')/name
        rows=trace(final_dir,1)[1]
        if not any(n[0]>700 and o[1]>0 and n[1]==0 for o,n in zip(rows,rows[1:])):
            final_dir=directory.parent/'finishes'/'C'/name
        source_rows=trace(final_dir,1)[1]
        death=next(n[0] for o,n in zip(source_rows,source_rows[1:]) if n[0]>700 and o[1]>0 and n[1]==0)
        win=next(t for t,_,a,b in source_rows if t>death and action(a) in (0x8a,0x2eb))
        if win-death>255:raise ValueError(f'Final victory delay exceeds a byte: {name}')
        self.final_victory_after.append(win-death)
        final_clip,final_report=finishing_clip(self,final_dir,out,name,end=win+120)
        self.final_clips.append(final_clip)
        from samsho4_executions import capture_directory,inspect_capture,EXECUTION_SETUPS
        from build_samsho4 import ROSTER
        reactions=[[255,255] for _ in ROSTER]
        for attacker_index,(attacker,arcade_id) in enumerate(ROSTER):
            if attacker not in EXECUTION_SETUPS or name not in EXECUTION_SETUPS:continue
            nc=capture_directory(directory.parent,attacker,name)
            evidence=inspect_capture(nc,arcade_id,fighter)
            self.execution_move_masks[len(self.execution_reactions)][attacker_index]|=1<<evidence['move']
            wait,_=finishing_clip(self,nc,out,f'{attacker}-{name}',end=evidence['begin'])
            cut,_=finishing_clip(self,nc,out,f'{attacker}-{name}',start=evidence['begin'],end=evidence['end'],execution=True)
            reactions[attacker_index]=[wait,cut]
            self.execution_report.setdefault(attacker,{})[name]=dict(**evidence,ready_clip=wait,victim_clip=cut)
        self.execution_reactions.append(reactions)
        self.finish_wait_clips.append(reactions[0][0]);self.cut_clips.append(reactions[0][1])
        animations=[255]*len(ROSTER)
        if name in EXECUTION_SETUPS:
            for victim_index,(victim,victim_id) in enumerate(ROSTER):
                if victim not in EXECUTION_SETUPS:continue
                nc=capture_directory(directory.parent,name,victim)
                evidence=inspect_capture(nc,fighter,victim_id)
                animation,_=finishing_clip(self,nc,out,f'{name}-attacker-{victim}',start=evidence['begin'],end=evidence['end'],side=1,execution=True)
                animations[victim_index]=animation
            if not fighter:self.execution_clip=animations[0]
        self.execution_clips.append(animations)
        (out/f'finish-reference-{name}.json').write_text(json.dumps(final_report,indent=2)+'\n')
        self.impacts.extend(impacts)
        self.constants = constants
        self.health_bonus = health_bonus
        self.random_table = random_table
        self.add_system_actions(directory.parent/'system-actions'/name,name)
        from samsho4_recovery import add_recoveries,repair_ground_reactions
        add_recoveries(self,directory.parent/'recovery',name)
        repair_ground_reactions(self,directory.parent,name)
        from samsho4_guard_break import add_guard_breaks
        add_guard_breaks(self,directory.parent/'guard-breaks',name)
        from samsho4_healing import add_healing
        add_healing(self,directory.parent/'healing',name)
        from samsho4_down_attack import add_down_attack
        add_down_attack(self,directory.parent/'down-attacks'/name,name)
        from samsho4_leaping import add_leaping
        add_leaping(self,directory.parent/'leaping'/name,name)
        from samsho4_combos import add_combos,annotate_normal_cancels
        from samsho4_weapons import add_weapons
        from samsho4_unarmed import add_unarmed
        mechanics=Path(__file__).resolve().parents[1]/'build/parity-combat-systems'
        identity=len(self.profiles)-1
        annotate_normal_cancels(self,directory.parent,identity,name)
        add_combos(self,mechanics,name)
        add_weapons(self,mechanics,name)
        add_unarmed(self,mechanics,name,identity,directory.parent)
        return self.art[art_base:]

    def add_system_actions(self,directory,name):
        from samsho4_visuals import attach_visuals
        if not hasattr(self,'system_lookup'):self.system_lookup=[];self.system_report={};self.system_direct=[]
        old_direct=self.direct_directory;self.direct_directory=directory
        data=trace(directory,12);attach_visuals(self,directory,data)
        guard_data=trace(directory.parent.parent/'system-guards'/name,6)
        raw_hits=defaultdict(list)
        for line in (directory/'damage.txt').read_text().splitlines():
            case,pc,value,_,victim=line.split()
            if pc=='44f0e' and victim=='108612':raw_hits[int(case)].append(int(value,16))
        lookup=[];report={}
        for kind,(label,far,near,state) in enumerate((('overhead',1,2,0xc1),('forward_kick',5,6,0xad),('back_low_kick',7,8,0xae),('forward_low_kick',9,10,0xaf))):
            start=next(t for t,_,a,_ in data[far] if t>=33 and action(a)==state)
            fields=clip(data[far],1,{state},start)
            hits=[r for o,r in zip(data[near],data[near][1:]) if r[1]<o[1]]
            pointers=[long(r[2],0x4e) for r in hits]
            if not 1<=len(hits)<=6 or len(set(pointers))!=len(hits) or len(raw_hits[near])!=len(hits):
                raise ValueError(f'Invalid system contacts {name} {label}')
            phase=0;phases={}
            for a in fields:
                pointer=long(a,0x4e)
                if pointer in pointers:phase=pointers.index(pointer)
                phases[pointer]=phase
            assert all(p in phases for p in pointers),(name,label,'Missing active frame')
            animation=self.add(fields,phases=phases,max_dx=127)
            pauses=[];reactions=[];fall=0
            for index,(tick,_,actor,victim) in enumerate(hits):
                pointer=pointers[index]
                pauses.append(max(0,min(48,sum(long(r[2],0x4e)==pointer for r in data[near])-sum(long(a,0x4e)==pointer for a in fields))))
                initial=action(victim);begin=tick
                previous=next(r for r in data[near] if r[0]==tick-1)
                if action(previous[3])==initial:begin-=1
                end=hits[index+1][0] if index+1<len(hits) else 300
                reaction=clip([r for r in data[near] if r[0]<end],2,{initial,0x1c,0x65,0x67,0x69,0x6f},begin)
                if any(action(a) in (0x65,0x67) for a in reaction):fall|=1<<index
                reactions.append(self.add(reaction,side=2,max_dx=127))
            def array(v,fill):return '{'+','.join(map(str,v+[fill]*(6-len(v))))+'}'
            lookup.append(sum(len(v) for v in DIRECT.values())+len(self.system_direct))
            crouch_damage=252-(data[3] if kind==0 else guard_data[kind*2-1])[-1][1]
            standing_damage=252-(data[4] if kind==0 else guard_data[kind*2])[-1][1]
            assert not(crouch_damage and standing_damage),(name,label,'Unclassified guard height')
            height=1 if crouch_damage else 2 if standing_damage else 0
            self.system_direct.append((animation,array(raw_hits[near],0),array(pauses,0),array(reactions,255),fall,4|(kind<<3)|height,0))
            report[label]=dict(kind=kind,far_case=far,near_case=near,start=start,frames=len(fields),raw=raw_hits[near],damage=252-hits[-1][1],hitstop=pauses,fall_mask=fall,actions=[state],clip=animation,reactions=reactions,guard_height=height,crouching_guard_damage=crouch_damage,standing_guard_damage=standing_damage)
            first,count=self.clips[self.clip_base+animation];records=self.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
            report[label].update(poses=[struct.unpack_from('<H',records,n+1)[0] for n in range(0,len(records),FRAME_BYTES)],durations=list(records[::FRAME_BYTES]),heights=list(records[3::FRAME_BYTES]),dx=[struct.unpack_from('<b',records,n+4)[0] for n in range(0,len(records),FRAME_BYTES)])
        self.system_lookup.append(lookup);self.system_report[name]=report
        self.direct_directory=old_direct

    def add_rising_reactions(self, name, fighter):
        """Retain each actual defender's reaction to every rising-slash hit."""
        lookup, report = [], {}
        stable=getattr(self,'stable_body_palette',False)
        self.stable_body_palette=True
        # Many strengths share an identical recovery. Reuse exact record
        # streams, including existing mirror reactions, rather than SPI space.
        streams = {bytes(self.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]): index-self.clip_base
                   for index, (first, count) in enumerate(self.clips) if index >= self.clip_base}
        for attacker, identity, directory in zip(("haohmaru", "genjuro"), (0, 7), self.rising_directories):
            strengths = []
            for case, rows in sorted(trace(directory, 3).items()):
                if any(word(row[2], 0x1e) != identity or word(row[3], 0x1e) != fighter for row in rows):
                    raise ValueError(f"Wrong arcade fighters in {attacker} versus {name}")
                hits = [new for old, new in zip(rows, rows[1:]) if new[1] < old[1]]
                expected = (2, 3, 4)[case-1] if identity == 0 else 2
                if len(hits) != expected or not hits[-1][1]:
                    raise ValueError(f"Incomplete rising slash: {attacker} {case} versus {name}")
                clips, reactions = [], []
                for phase, (tick, health, _, victim) in enumerate(hits):
                    end = hits[phase+1][0] if phase+1 < len(hits) else 400
                    fields = clip([row for row in rows if row[0] < end], 2,
                                  {action(victim), 0x65, 0x69}, tick)
                    if phase+1 == len(hits) and not {0x65, 0x69} <= {action(actor) for actor in fields}:
                        raise ValueError(f"Missing knockdown recovery: {attacker} {case} versus {name}")
                    start = len(self.frames)
                    previous = next(old[3] for old, new in zip(rows, rows[1:]) if new[0] == tick)
                    index = self.add(fields, side=2, max_dx=127, origin=word(previous, 0x2e, True))
                    records = bytes(self.frames[start:])
                    if records in streams:
                        self.clips.pop()
                        del self.frames[start:]
                        index = streams[records]
                    else:
                        streams[records] = index
                    clips.append(index)
                    reactions.append(dict(clip=clips[-1], tick=tick, health=health, fields=len(fields),
                        poses=[struct.unpack_from("<H", records, offset+1)[0]
                               for offset in range(0, len(records), FRAME_BYTES)],
                        durations=list(records[::FRAME_BYTES]),
                        heights=list(records[3::FRAME_BYTES]),
                        dx=[struct.unpack_from("b", records, offset+4)[0]
                            for offset in range(0, len(records), FRAME_BYTES)]))
                strengths.append(clips + [255] * (4-len(clips)))
                report[f"{attacker}_{'ABC'[case-1]}"] = dict(damage=252-hits[-1][1], reactions=reactions,
                    max_lift=max((height*15+14)//28 for reaction in reactions for height in reaction["heights"]))
            lookup.append(strengths)
        self.rising_reactions.append(lookup)
        self.stable_body_palette=stable
        self.rising_report[name] = report

    def add_dash_attacks(self, directory, name):
        saved = self.direct_directory
        self.direct_directory = directory
        attacks = []
        movement_actions = {0, 0xc, 0x35, 0x37, 0x138}
        captures = trace(directory, 5)
        from samsho4_visuals import attach_visuals
        attach_visuals(self,directory.parent.parent/'dash-visuals'/name,captures)
        for case in range(2, 6):
            rows = captures[case]
            windup = next(i for i, row in enumerate(rows) if row[0] == 75)
            if action(rows[windup][2]) != 0x35:
                raise ValueError(f"Dash attack capture never entered a run for {name} {'ABCD'[case-2]}")
            fields = []
            for _, _, actor, _ in rows[windup + 1:]:
                if action(actor) in movement_actions:
                    break
                fields.append(actor)
            if not fields or action(fields[0]) != 0x24c + case - 2:
                raise ValueError(f"Dash attack capture missed the button for {name} {'ABCD'[case-2]}")
            origin = word(rows[windup][2], 0x2e, True)
            attacks.append(self.add(fields, max_dx=127, origin=origin))
        self.dash_attacks.append(attacks)
        self.direct_directory = saved

    def add_tornado(self, directory, out):
        cases = trace(directory, 6)
        actors = defaultdict(list)
        for case, tick, actor in struct.iter_unpack("<HH256s", (directory / "tornado.bin").read_bytes()):
            actors[case].append((tick, actor))
        saved = self.direct_directory
        self.direct_directory = directory
        reference = {}
        for i, (action_id, flight_id) in enumerate(zip(range(0x1b0, 0x1b3), (0x1b6, 0x1b7, 0x168)), 1):
            whiff, contact = cases[i], cases[i + 3]
            casting = clip(whiff, 1, {action_id}, 35)
            start = next(tick for tick, _, actor, _ in whiff if actor is casting[0])
            cast = self.add(casting)
            flight = [(tick, actor) for tick, actor in actors[i] if action(actor) == flight_id]
            spawn = flight[0][0]
            speed = word(flight[1][1], 0x2e) - word(flight[0][1], 0x2e)
            boxes = self.box_records(flight[0][1])
            if len(boxes) != 2 or any(self.box_records(actor) != boxes for _, actor in flight):
                raise ValueError("Unexpected tornado collision records")
            box = "{" + ",".join(map(str, struct.unpack("4b", boxes[0][2:]))) + "}"
            hits = [(t, hp) for (_, old, _, _), (t, hp, _, _) in zip(contact, contact[1:]) if hp < old]
            if len(hits) != 2 or hits[-1][1] != 226:
                raise ValueError("Expected arcade tornado launch and landing damage")
            hit, landing = hits[0][0], hits[1][0]
            victim = clip(contact, 2, {0x500, 0x502, 0x504}, hit - 1)
            reaction = self.add(victim, side=2, max_dx=127)
            self.tornado.append((cast, spawn - start, speed, len(flight), reaction, landing-hit, box))
            reference["ABC"[i-1]] = dict(cast_fields=len(casting), launch_field=spawn-start,
                                          speed=speed, travel_fields=len(flight), damage=26,
                                          landing_after=landing-hit)
        self.direct_directory = saved
        (out / "tornado-reference.json").write_text(json.dumps(reference, indent=2) + "\n")

    def add_direct_specials(self, fighter):
        lookup = [[255] * 4 for _ in range(4)]
        self.direct_lookup.append(lookup)
        if fighter not in DIRECT:
            return
        plan = direct_cases(fighter)
        data = trace(self.direct_directory, len(plan))
        from samsho4_visuals import attach_visuals
        attach_visuals(self,self.direct_directory.parent.parent/'special-visuals'/fighter,data)
        index = {(move.name, button, distance): i for i, (move, button, distance) in enumerate(plan, 1)}
        commands={(move.name,button):move for move,button,_ in plan}
        raw_hits = defaultdict(list)
        for line in (self.direct_directory / "damage.txt").read_text().splitlines():
            case, pc, value, _, victim = line.split()
            if pc == "44f0e" and victim == "108612":
                raw_hits[int(case)].append(int(value, 16))
        for name, button, actions in DIRECT[fighter]:
            far, near = (index[name, button, distance] for distance in ("far", "near"))
            start = next(tick for tick, _, actor, _ in data[far]
                         if tick >= 35 and action(actor) == actions[0])
            fields = clip(data[far], 1, set(actions), start)
            hits = [(tick, hp, actor, victim) for (_, old, _, _), (tick, hp, actor, victim)
                    in zip(data[near], data[near][1:]) if hp < old]
            pointers = [long(actor, 0x4e) for _, _, actor, _ in hits]
            teleport=name=='tsukigakure'
            if (not teleport and not 1 <= len(hits) <= 6) or len(set(pointers)) != len(hits) or len(raw_hits[near]) != len(hits) or (teleport and hits):
                raise ValueError(f"Unexpected arcade hits for {fighter} {name} {button}")
            phases, phase = {}, 0
            for actor in fields:
                pointer = long(actor, 0x4e)
                if pointer in pointers:
                    phase = pointers.index(pointer)
                phases[pointer] = phase
            if not all(pointer in phases for pointer in pointers):
                raise ValueError(f"Arcade contact is missing from the far animation for {name} {button}")
            events={};distance=0;warp=None
            if teleport:
                # The destination is relative to the live opponent, not a fixed
                # displacement from the caster. Preserve its exact actor tick.
                transitions=[]
                for case in (far,near):
                    row=next(row for row in data[case] if row[0]>=start and action(row[2])==actions[1])
                    transitions.append((row[0],word(row[2],0x2e,True)-word(row[3],0x2e,True)))
                assert transitions[0]==transitions[1],(fighter,name,button,transitions)
                tick,offset=transitions[0];distance=abs(offset);warp=tick-start
                assert 0<distance<=256
                events[warp]=128
                # The arcade chooses its destination side two actor updates
                # before moving, including when the opponent crossed over.
                events[warp-2]=64
                face=bool(fields[0][0xf]&2)
                for field,actor in enumerate(fields):
                    changed=bool(actor[0xf]&2)
                    if changed!=face:
                        assert field==warp-2
                        face=changed
            animation = self.add(fields, phases=phases, max_dx=127,motion=not teleport,events=events)
            pause, reactions = [], []
            fall = 0
            for i, (tick, _, _, victim) in enumerate(hits):
                pointer = pointers[i]
                freeze = sum(long(row[2], 0x4e) == pointer for row in data[near]) - sum(
                    long(actor, 0x4e) == pointer for actor in fields)
                pause.append(max(0, min(freeze, 48)))
                state = action(victim)
                reaction_tick = tick
                if state == 0x50e:
                    # The rushing punch starts the launch one field before
                    # the ROM commits its health subtraction.
                    previous = next(row for row in data[near] if row[0] == tick-1)
                    assert action(previous[3]) == state
                    reaction_tick -= 1
                # Include only this reaction window when the next hit uses the same action.
                end = hits[i + 1][0] if i + 1 < len(hits) else 400
                victim_fields = clip([row for row in data[near] if row[0] < end], 2,
                                     {state,0x65,0x67,0x69,0x6f}|({0xda} if name=='resshinzan' else {0x18a} if state==0x12e else {0x510} if state==0x50e else set()), reaction_tick)
                if state in (0xfe, 0xda, 0xd8) or any(action(actor) in (0x65,0x67) for actor in victim_fields):
                    fall |= 1 << i
                reactions.append(self.add(victim_fields, side=2, max_dx=127))
            def array(values, fill):
                return "{" + ",".join(map(str, values + [fill] * (6 - len(values)))) + "}"
            # Runtime derives the chain's complete contact mask from this bit.
            if not teleport and fall != 1 << (len(hits)-1):
                raise ValueError(f'Direct chain needs its final knockdown: {fighter} {name} {button}')
            motion = MOTIONS[commands[name,button].motion]
            for alias in button + DIRECT_ALIASES.get(fighter, {}).get((name, button), ""):
                lookup[motion]["ABCD".index(alias)] = len(self.direct)
            self.direct.append((animation, array(raw_hits[near], 0), array(pause, 0),
                                array(reactions, 255), fall, int(name == "resshinzan"),distance|(32768 if teleport and offset>0 else 0)))
            self.direct_report.setdefault(fighter, {})[f"{name}_{button}"] = dict(
                damage=252-hits[-1][1] if hits else 0, raw=raw_hits[near], hitstop=pause, frames=len(fields),
                start=start, far_case=far, near_case=near, actions=list(actions),
                teleport_distance=distance,teleport_after=warp,events=events,
                orient_after=warp-2 if teleport else None,
                turn_behind=bool(teleport and offset>0),
                aliases=DIRECT_ALIASES.get(fighter, {}).get((name, button), ""))

    def write(self, out):
        if hasattr(self,'combo_lookup'):
            from samsho4_combos import configure_rates,configure_contacts
            configure_contacts(self)
            configure_rates(self,Path(__file__).resolve().parents[1]/'build/parity-combat-systems')
        assert len(self.clips) < 65536 and len(self.art)<32768
        assert len(self.frames) % FRAME_BYTES == 0 and len(getattr(self,'box_type_records',self.box_types)) <= 256
        def flags(kind, base, fighter):
            value = long(self.p1, base + kind * 4)
            if value & 0xc0000000 == 0xc0000000:
                table_base = 0x94930 if base == 0x94130 else 0x952e0
                table = long(self.p1, table_base + fighter * 4)
                value = long(self.p1, table + (value & 0xffff))
            return value
        impact_records,impact_indices,impact_report=pack_impact_records(self.impacts)
        (out/'impact-packing-checks.json').write_text(json.dumps(impact_report,indent=2)+'\n')
        packed, self.bank_starts, packed_clips, packing = pack_combat_records(
            self.frames, self.clips, [profile[0] for profile in self.profiles])
        # Jump trajectories share the already-preloaded fighter combat bank.
        # Keep checkpoint profiles in source-index form; serialize bank-local
        # byte offsets so both controller slots use their selected fighter.
        banks=[];profiles=[];starts=[];position=0
        ends=self.bank_starts[1:]+[len(packed)]
        for identity,(profile,first,end) in enumerate(zip(self.profiles,self.bank_starts,ends)):
            bank=bytearray(packed[first:end]);offsets=[]
            indices=json.loads(profile[8].replace('{','[').replace('}',']'))
            lengths=json.loads(profile[9].replace('{','[').replace('}',']'))
            for index,length in zip(indices,lengths):
                offsets.append(len(bank))
                raw=b''.join(struct.pack('<Bb',*point) for point in self.jumps[index:index+length])
                assert len(raw)==length*2
                bank.extend(raw)
                assert bank[offsets[-1]:offsets[-1]+length*2]==raw
            if hasattr(self,'heal_fx'):
                if not identity:self.heal_fx_offsets=[]
                self.heal_fx_offsets.append(len(bank))
                bank.extend(b''.join(struct.pack('<HHbb',*p) for p in self.heal_fx[identity]))
            if hasattr(self,'leap_paths'):
                if not identity:self.leap_offsets=[]
                self.leap_offsets.append(len(bank));bank.extend(self.leap_paths[identity])
            if hasattr(self,'weapon_paths'):
                if not identity:self.weapon_offsets=[]
                weapon_offsets=[]
                for path in self.weapon_paths[identity]:weapon_offsets.append(len(bank));bank.extend(path)
                self.weapon_offsets.append(weapon_offsets)
            if hasattr(self,'art_records'):
                from samsho4_arts import write_paths
                write_paths(self,identity,bank)
            if hasattr(self,'combo_lookup'):
                from samsho4_combos import write_nodes
                write_nodes(self,identity,bank)
            if len(bank)>0xffffff:raise ValueError('Combat bank exceeds 24-bit offsets')
            starts.append(position);position+=len(bank);banks.append(bank)
            profiles.append((*profile[:8],'{'+','.join(map(str,offsets))+'}',profile[9]))
            packing[identity]['jump_bytes']=sum(lengths)*2
            packing[identity]['packed_bytes']=len(bank)
        packed=b''.join(banks);self.bank_starts=starts
        (out / "combat-packing-checks.json").write_text(json.dumps(
            dict(passed=True, expanded_bytes=len(self.frames), packed_bytes=len(packed), banks=packing), indent=2) + "\n")
        lines = [f"#define SS4_FRAME_BYTES {STORED_FRAME_BYTES}","#define SS4_DIRECTORY_BYTES 4",f"#define SS4_BOX_POOL_OFFSET {packing[0]['box_pool_offset']}"]
        lines.extend(f"#define SS4_{name} {index}" for name, index in (self.names | self.special).items())
        
        for name in ("RAGE_CAP", "COUNTER_BASE"):
            lines.append(f"#define SS4_{name} {self.constants[name]}")
        for name, c_type, data in (("low_health", "int8_t", self.health_bonus),
                                   ("counter_random", "uint8_t", self.random_table)):
            lines.append(f"static const {c_type} ss4_{name}[] FLASH={{")
            lines.extend("    " + ",".join(map(str, data[i:i+16])) + ","
                         for i in range(0, len(data), 16))
            lines.append("};")
        lines.append('static const uint16_t ss4_impact_offsets[] FLASH={'+','.join(map(str,impact_indices))+'};')
        # Retained export checkpoints predate the kick column. Missing inputs
        # remain unavailable when their original three-column rows are reused.
        art_base = len(self.direct)+len(self.system_direct)
        lookup = json.dumps([[[art_base-1-v if v<0 else v for v in row]+[255]*(4-len(row)) for row in fighter]
                             for fighter in self.direct_lookup]).replace("[", "{").replace("]", "}")
        lines.append(f"static const uint8_t ss4_special_lookup[][4][4] FLASH={lookup};")
        lines.append(f"#define SS4_SYSTEM_BASE {sum(len(v) for v in DIRECT.values())}")
        if hasattr(self,'art_records'):
            from samsho4_arts import write_tables
            write_tables(self,lines,art_base)
        lines.append('static const uint8_t ss4_system_lookup[][4] FLASH='+json.dumps(self.system_lookup).replace('[','{').replace(']','}')+';')
        (out/'system-action-reference.json').write_text(json.dumps(self.system_report,indent=2)+'\n')
        lines.append('static const uint8_t ss4_recovery_lookup[][2][3] FLASH='+json.dumps(self.recovery_lookup).replace('[','{').replace(']','}')+';')
        lines.append('static const uint8_t ss4_down_lookup[][2] FLASH='+json.dumps(self.down_lookup).replace('[','{').replace(']','}')+';')
        lines.append('static const uint8_t ss4_recovery_timing[][2] FLASH='+json.dumps(self.recovery_timing).replace('[','{').replace(']','}')+';')
        (out/'recovery-reference.json').write_text(json.dumps(self.recovery_report,indent=2)+'\n')
        if hasattr(self,'reaction_repairs'):(out/'reaction-repair-reference.json').write_text(json.dumps(self.reaction_repairs,indent=2)+'\n')
        if hasattr(self,'heal_lookup'):
            for key,data,dim,ctype in (('lookup',self.heal_lookup,'[][2]','uint8_t'),('turn',self.turn_lookup,'[]','uint8_t'),('fx_offset',self.heal_fx_offsets,'[]','uint32_t')):
                lines.append('static const '+ctype+' ss4_heal_'+key+dim+' FLASH='+json.dumps(data).replace('[','{').replace(']','}')+';')
            lines.append('#define SS4_HEAL_FX_FIELDS '+str(len(self.heal_fx[0])))
            (out/'healing-reference.json').write_text(json.dumps(self.heal_report,indent=2)+'\n')
        if hasattr(self,'down_attack_lookup'):
            for key,data,dim in (('attack',self.down_attack_lookup,'[][2]'),('hurt',self.down_hurt,'[][2]'),('hurt_age',self.down_hurt_age,'[][2]')):
                lines.append('static const uint8_t ss4_down_'+key+dim+' FLASH='+json.dumps(data).replace('[','{').replace(']','}')+';')
            lines.append('#define SS4_DOWN_RANGE '+str(word(self.p1,0x5ad46)))
            (out/'down-attack-reference.json').write_text(json.dumps(self.down_attack_report,indent=2)+'\n')
        if hasattr(self,'weapon_clips'):
            for key,data,dim,ctype in (('clips',self.weapon_clips,'[][9]','uint8_t'),('offsets',self.weapon_offsets,'[][3]','uint32_t'),('lengths',self.weapon_lengths,'[][3]','uint8_t')):
                lines.append('static const '+ctype+' ss4_weapon_'+key+dim+' FLASH='+json.dumps(data).replace('[','{').replace(']','}')+';')
            lines.append('#define SS4_WEAPON_COUNT 9')
            lines.append('#define SS4_WEAPON_PICKUP_RANGE '+str(word(self.p1,0x5ad18)))
            lines.append('static const uint16_t ss4_unarmed_map[][256] FLASH='+json.dumps(self.unarmed_map).replace('[','{').replace(']','}')+';')
            (out/'weapon-reference.json').write_text(json.dumps(self.weapon_report,indent=2)+'\n')
            from samsho4_unarmed import BARE_HURTS
            for key,data,dim,ctype in (('profiles',self.bare_profiles,'[][24][2]','Ss4BareImpact'),('reactions',self.bare_reactions,'[]['+str(len(BARE_HURTS))+']','uint16_t'),('recovery_timing',self.bare_recovery_timing,'[][2]','uint8_t'),('down_age',self.bare_down_age,'[][2]','uint8_t'),('final_after',self.bare_final_after,'[]','uint8_t')):
                lines.append('static const '+ctype+' ss4_bare_'+key+dim+' FLASH='+json.dumps(data).replace('[','{').replace(']','}')+';')
            lines.append('#define SS4_BARE_CATALOG '+str(len(BARE_HURTS)))
            from build_samsho4 import ROSTER
            lines.append('static const uint8_t ss4_bare_damage[][3] FLASH='+json.dumps([[word(self.p1,table+fighter*4+2) for table in (0x5c83c,0x5c8cc,0x5c914)] for _,fighter in ROSTER]).replace('[','{').replace(']','}')+';')
            (out/'unarmed-reference.json').write_text(json.dumps(self.unarmed_report,indent=2)+'\n')
        if hasattr(self,'normal_cancel_report'):
            lines.append('#define SS4_NORMAL_CANCEL_FLAGS 1')
            (out/'normal-cancel-reference.json').write_text(json.dumps(self.normal_cancel_report,indent=2)+'\n')
        if hasattr(self,'combo_lookup'):
            from samsho4_combos import write_tables as write_combo_tables
            write_combo_tables(self,lines)
            (out/'combo-reference.json').write_text(json.dumps(self.combo_report,indent=2)+'\n')
        if hasattr(self,'leap_lookup'):
            lines.append('static const uint8_t ss4_leap_clips[][5] FLASH='+json.dumps(self.leap_lookup).replace('[','{').replace(']','}')+';')
            lines.append('static const uint32_t ss4_leap_paths[] FLASH='+json.dumps(self.leap_offsets).replace('[','{').replace(']','}')+';')
            (out/'leaping-reference.json').write_text(json.dumps(self.leap_report,indent=2)+'\n')
        if hasattr(self,'guard_lookup'):
            for key,data,dim in (('lookup',self.guard_lookup,'[][5]'),('timing',self.guard_timing,'[]')):
                lines.append('static const uint8_t ss4_guard_'+key+dim+' FLASH='+json.dumps(data).replace('[','{').replace(']','}')+';')
            ranges=self.guard_ranges
            lines.append('static const uint8_t ss4_guard_range[][13] FLASH='+json.dumps(ranges).replace('[','{').replace(']','}')+';')
            (out/'guard-break-reference.json').write_text(json.dumps(self.guard_report,indent=2)+'\n')
        dash = json.dumps(self.dash_attacks).replace("[", "{").replace("]", "}")
        lines.append(f"static const uint8_t ss4_dash_attacks[][4] FLASH={dash};")
        for name, values in (('final_clips',self.final_clips),('finish_wait_clips',self.finish_wait_clips),('cut_clips',self.cut_clips),('final_victories',self.final_victories),('final_holds',self.final_holds),('final_victory_after',self.final_victory_after)):
            lines.append(f"static const uint8_t ss4_{name}[] FLASH="+json.dumps(values).replace('[','{').replace(']','}')+';')
        if hasattr(self,'collapse_clips'):
            lines.append('static const uint16_t ss4_collapse_clips[] FLASH='+json.dumps(self.collapse_clips).replace('[','{').replace(']','}')+';')
        if hasattr(self,'blown_clips'):
            lines.append('#define SS4_BLOWN_CLIPS 1')
            lines.append('static const uint16_t ss4_blown_clips[] FLASH='+json.dumps(self.blown_clips).replace('[','{').replace(']','}')+';')
        lines.append(f"#define SS4_HAOH_EXECUTION {self.execution_clip}")
        for name,values in (('execution_clips',self.execution_clips),('execution_move_masks',self.execution_move_masks),('execution_reactions',self.execution_reactions)):
            dimensions='[][13][2]' if name=='execution_reactions' else '[][13]'
            lines.append(f'static const uint8_t ss4_{name}{dimensions} FLASH='+json.dumps(values).replace('[','{').replace(']','}')+';')
        (out/'execution-reference.json').write_text(json.dumps(self.execution_report,indent=2)+'\n')
        rising = json.dumps(self.rising_reactions).replace("[", "{").replace("]", "}")
        lines.append(f"static const uint8_t ss4_rising_reactions[][2][3][4] FLASH={rising};")
        (out / "rising-reaction-reference.json").write_text(json.dumps(self.rising_report, indent=2) + "\n")
        (out / "special-reference.json").write_text(json.dumps(self.direct_report, indent=2) + "\n")
        for name, declaration, values in (
            ("ss4_direct_specials", "Ss4Special", self.direct+self.system_direct),
            ("ss4_tornado", "Ss4Tornado", self.tornado),
            ("ss4_profiles", "Ss4Profile", profiles),
            ("ss4_impacts", "Ss4Impact", impact_records),
            ("ss4_box_types", "Ss4BoxType", getattr(self,'box_type_records',None) or [(flags(k, 0x94130, fighter), flags(k, 0x94530, fighter), int(7 <= (k & 15) <= 9),
                                             k, word(self.p1, 0x5c2d2 + param * 4) & 255)
                                            for k, param, fighter in self.box_types]),
        ):
            lines.append(f"static const {declaration} {name}[] FLASH={{")
            lines.extend("    {" + ",".join(map(str, row)) + "}," for row in values)
            lines.append("};")
        lines.append("#ifndef __AVR__")
        lines.append('static const uint32_t ss4_clips[][2]={')
        lines.extend('    {'+','.join(map(str,row))+'},' for row in packed_clips)
        lines.append('};')
        lines.append("static const uint32_t ss4_bank_starts[]={" + ",".join(map(str, self.bank_starts)) + "};")
        lines.append("static const uint8_t ss4_frame_data[]={")
        lines.extend("    " + ",".join(map(str, packed[i:i+32])) + ","
                     for i in range(0, len(packed), 32))
        lines.extend(("};", "#endif"))
        (out / "samsho4_combat_data.h").write_text("\n".join(lines) + "\n")
        return packed
