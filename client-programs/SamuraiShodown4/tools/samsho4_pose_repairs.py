"""Repair retained body drawings whose export no longer matches the arcade.

The retained export checkpoint keeps every drawing it was built with. Three
kinds of them are wrong, and these are redrawn from the same captures:

* Getting up after a knockdown: the knockdown captures hold the attacker's
  colours in the defender's palette banks, so the knockdown clip is redrawn
  with the defender's own costume, as every later export already does.
* Victory poses anchored on a stale origin (Haohmaru's first victory walks
  across the screen): the offsets are taken again from the arcade actor.
* Props drawn with their own palette (Genjuro's sake bowl) are added to the
  victory drawings that hold them.

Only a drawing whose pixels or offsets change is replaced; the report lists
each replacement for the checks.
"""
import struct
from collections import Counter
from itertools import groupby

import numpy as np
from PIL import Image

from samsho4_combat import FRAME_BYTES, clip, draw_pose, long, trace, word

# Palette banks of props a fighter holds in the victory poses.
# Amakusa's 0x8f is the light pillar of her victory, partly drawn in front of her.
PROP_BANKS = dict(genjuro={0x95}, gaira={0x97}, amakusa={0x8e, 0x8f})


def _directories(exp, side):
    folders = [exp.directory, exp.movement, exp.victory_directory, exp.knockdown_directory,
               *exp.rising_directories, exp.final_victory_directory]
    return folders


def _choose(exp, side, pointer, stable):
    """Return (art, path) as Exporter.pose chooses it, from current code."""
    for folder in _directories(exp, side):
        paths = sorted(folder.glob(f'{side}-{pointer:08x}-*.bin'))
        found = [(draw_pose(exp.neo, path, side, exp.palette_source, stable_palette=stable), path) for path in paths]
        found = [(art, path) for art, path in found if art is not None]
        if found:
            geometry = Counter(art[:3] for art, _ in found)
            return max(found, key=lambda item: (geometry[item[0][:3]], np.count_nonzero(item[0][3][0][:, :, 3])))
    return None, None


def _victory_fields(exp, name):
    victory = clip(trace(exp.victory_directory, 1)[1], 1, {0x8a, 0x8c}, 40)
    runs = [list(rows) for _, rows in groupby(victory, key=lambda actor: long(actor, 0x4e))]
    terminal = runs.pop()
    return [actor for run in runs for actor in run], terminal[-60:]


def _final_fields(exp):
    rows = trace(exp.final_victory_directory, 1)[1]
    death = next(n[0] for o, n in zip(rows, rows[1:]) if n[0] > 700 and o[1] > 0 and n[1] == 0)
    victory = clip(rows, 1, {0x8a, 0x2eb, 0x90, 0x92}, death)
    runs = [list(rows) for _, rows in groupby(victory, key=lambda actor: long(actor, 0x4e))]
    terminal = runs.pop()
    return [actor for run in runs for actor in run], terminal[-60:]


def _with_prop(exp, art, path, banks):
    """Add the prop strips next to the body chain to a body drawing."""
    neo = exp.neo
    raw = np.fromfile(path, dtype='<u2')
    actor = path.with_suffix('.actor').read_bytes()
    sprites = raw[4096:].reshape(382, 67)
    roots = list(np.flatnonzero((sprites[:, 1] & 64) == 0))
    chains = list(zip(roots, (*roots[1:], len(sprites))))

    def banks_of(first, stop):
        zoom, vertical = int(sprites[first, 0]), int(sprites[first, 1])
        used = (neo.native_height(zoom, vertical & 63) + 15) // 16
        tiles = sprites[first:stop, 3:3 + 2 * used:2]
        return {int(b) >> 8 for t, b in zip(tiles.flat, sprites[first:stop, 4:4 + 2 * used:2].flat) if t}

    fighter = set(range(0x80, 0x84))
    body = [(a, b) for a, b in chains if a >= 111 and sprites[a, 1] & 63 and sprites[a, 1] != 0x5555 and banks_of(a, b) & fighter]
    props = [(a, b) for a, b in chains if a >= 111 and sprites[a, 1] & 63 and sprites[a, 1] != 0x5555 and banks_of(a, b) & banks]
    if not body or not props:
        return None
    lo, hi = min(a for a, _ in body), max(b for _, b in body)
    # Only props adjacent to the body's strips belong to this actor.
    group = sorted(body + props)
    start = next(i for i, c in enumerate(group) if c[0] == lo)
    while start and group[start - 1][1] == group[start][0]:
        start -= 1
    end = start
    while end + 1 < len(group) and group[end][1] == group[end + 1][0]:
        end += 1
    lo, hi = group[start][0], group[end][1]
    if not any(lo <= a < hi for a, _ in props):
        return None
    options = dict(transparent=True, overscan=True, strip_range=(lo, hi))
    body_image = neo.render(raw, include_palettes=fighter, **options)
    prop_image = neo.render(raw, include_palettes=banks, **options)
    # Where the prop's strips come after the body's, the prop is drawn over it.
    full_image = np.array(neo.render(raw, include_palettes=fighter | banks, **options))
    prop_pixels, body_pixels = np.array(prop_image), np.array(body_image)
    front = (prop_pixels[:, :, 3] > 0) & (body_pixels[:, :, 3] > 0) & np.all(full_image == prop_pixels, axis=2)
    body_box, prop_box = body_image.getbbox(), prop_image.getbbox()
    if body_box is None or prop_box is None:
        return None
    union = (min(body_box[0], prop_box[0]), min(body_box[1], prop_box[1]),
             max(body_box[2], prop_box[2]), max(body_box[3], prop_box[3]))
    (width, height), x, y, variants = art
    # The body drawing must be the body render, downscaled as _draw_pose does.
    if width != (round((body_box[2] - body_box[0]) / 2) + 1) & ~1 or height != round((body_box[3] - body_box[1]) * 120 / 224):
        return None
    mirrored = bool(actor[0xf] & 2)
    new_width = (round((union[2] - union[0]) / 2) + 1) & ~1
    new_height = round((union[3] - union[1]) * 120 / 224)
    if new_width > 160 or new_height > 128:
        return None
    prop = prop_image.crop(union).resize((new_width, new_height), Image.Resampling.NEAREST)
    if mirrored:
        prop = prop.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    prop = np.array(prop)
    over = Image.fromarray(front).crop(union).resize((new_width, new_height), Image.Resampling.NEAREST)
    if mirrored:
        over = over.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    over = np.array(over)
    left = round((body_box[0] - union[0]) / 2)
    if mirrored:
        left = new_width - width - left
    top = round((body_box[1] - union[1]) * 120 / 224)
    left = max(0, min(new_width - width, left));top = max(0, min(new_height - height, top))
    result = []
    for variant in variants:
        canvas = prop.copy()
        region = canvas[top:top + height, left:left + width]
        mask = (variant[:, :, 3] > 0) & ~over[top:top + height, left:left + width]
        region[mask] = variant[mask]
        result.append(canvas)
    shift = ((union[0] + union[2]) - (body_box[0] + body_box[2])) / 4
    new_x = x + round(-shift if mirrored else shift)
    new_y = y + round((union[3] - body_box[3]) * 120 / 224)
    return ((new_width, new_height), max(-40, min(40, new_x)), max(-50, min(50, new_y)), tuple(result))


def repair_fighter(exp, name, identity, clip_start):
    """Return {report index: new drawing} and the report for one fighter."""
    names = exp.names
    cases = trace(exp.directory)
    fighter = word(cases[1][0][2], 0x1e)
    fall = cases[29] if fighter else cases[46]
    knockdown = clip(trace(exp.knockdown_directory, 1)[1], 2, {0xfe, 0x65, 0x69}, 40)
    victory, hold = _victory_fields(exp, name)
    final, final_hold = _final_fields(exp)
    plan = [('FALL', names['FALL'], clip(fall, 2, {0xd8, 0x1c}, 45), 2, True),
            ('KNOCKDOWN', names['KNOCKDOWN'], knockdown, 2, True),
            ('KO', names['KO'], clip(cases[66], 2, {0x100}, 40), 2, True),
            ('VICTORY', names['VICTORY'], victory, 1, False),
            ('VICTORY_HOLD', names['VICTORY_HOLD'], hold, 1, False),
            ('FINAL_VICTORY', exp.final_victories[identity], final, 1, False),
            ('FINAL_HOLD', exp.final_holds[identity], final_hold, 1, False)]
    props = PROP_BANKS.get(name, set())
    repairs, report, repaired = {}, [], set()

    def same(a, b, alpha=False):
        return a[0] == b[0] and all(np.array_equal(x[:, :, 3], y[:, :, 3]) if alpha else np.array_equal(x, y)
                                    for x, y in zip(a[3], b[3]))
    targets = {}

    def target_of(side, pointer, stable):
        if (side, pointer) not in targets:
            drawn, path = _choose(exp, side, pointer, False)
            target = None
            if drawn is not None:
                target = _choose(exp, side, pointer, True)[0] if stable else drawn
                if props and side == 1:
                    target = _with_prop(exp, target, path, props) or target
            targets[side, pointer] = drawn, target
        return targets[side, pointer]

    def entry(label, pose, pointer, old, target, **extra):
        outline = not same(old, target, alpha=True)
        return dict(clip=label, pose=pose, pointer=f'{pointer:08x}', offsets=[list(old[1:3]), list(target[1:3])],
                    size=[list(old[0]), list(target[0])], colors=not outline and not same(old, target), outline=outline, **extra)
    for label, relative, fields, side, stable in plan:
        first, count = exp.clips[clip_start + relative]
        records = [(exp.frames[n * FRAME_BYTES], struct.unpack_from('<H', exp.frames, n * FRAME_BYTES + 1)[0])
                   for n in range(first, first + count)]
        if side == 1 and sum(d for d, _ in records) == len(fields):
            # The victory clips still follow the capture field for field: each
            # record is repaired for the pointer of the fields it covers, since
            # drawings that look alike (a float, a bob) differ in offsets.
            position = 0
            for n, (duration, pose) in enumerate(records, first):
                span = [long(actor, 0x4e) for actor in fields[position:position + duration]]
                position += duration
                pointer = max(set(span), key=span.count)
                drawn, target = target_of(side, pointer, stable)
                old = exp.art[pose]
                if drawn is None or not same(old, drawn) or (same(old, target) and old[1:3] == target[1:3]):
                    continue
                repairs[len(report)] = target
                report.append(entry(label, pose, pointer, old, target, record=n))
            continue
        poses = list(dict.fromkeys(pose for _, pose in records))
        for pointer in dict.fromkeys(long(actor, 0x4e) for actor in fields):
            # The retained drawing is recognised by its pixels as exported then.
            drawn, target = target_of(side, pointer, stable)
            if drawn is None:
                continue
            for pose in poses:
                if pose in repaired or not same(exp.art[pose], drawn):
                    continue
                old = exp.art[pose]
                if same(old, target) and old[1:3] == target[1:3]:
                    continue
                repaired.add(pose)
                repairs[len(report)] = target
                report.append(entry(label, pose, pointer, old, target))
    return repairs, report


def apply_repairs(exp, name, identity, clip_start, first_art):
    """Repair one fighter's retained drawings in the export.

    A victory drawing may be shared with other clips, such as the idle stance,
    or with a look-alike field, so a repaired victory record is pointed at a
    drawing of its own, appended to the export. Recoloured knockdown drawings
    are replaced in place. Returns the report; exp.pose_repairs lists the
    drawings replaced in place, which keep no pixels from the retained export."""
    repairs, report = repair_fighter(exp, name, identity, clip_start)
    replaced = getattr(exp, 'pose_repairs', None)
    if replaced is None:
        replaced = exp.pose_repairs = {}
    for index, entry in enumerate(report):
        pose, art = entry['pose'], repairs[index]
        if 'record' in entry:
            # Victory records get drawings of their own: the retained one may
            # also serve the idle stance or a look-alike field.
            key = (art[0], art[1], art[2], *(v.tobytes() for v in art[3]))
            if key not in exp.art_ids:
                exp.art_ids[key] = len(exp.art);exp.art.append(art)
            entry['new_pose'] = exp.art_ids[key]
            struct.pack_into('<H', exp.frames, entry['record'] * FRAME_BYTES + 1, entry['new_pose'])
        else:
            exp.art[pose] = art
            replaced[pose] = 'colors' if entry['colors'] else 'offsets'
    return report
