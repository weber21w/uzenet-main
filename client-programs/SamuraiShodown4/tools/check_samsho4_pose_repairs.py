"""Compare the exported knockdown and victory drawings with the arcade captures.

For every fighter in the build's export checkpoint:
* the fall, knockdown and knockout drawings use only the fighter's own
  costume colours (the arcade knockdown captures hold the attacker's colours);
* every pose of the first and final victory clips is drawn as the arcade
  capture renders it now: same outline, colours and offsets, with the props
  that have their own palette (Genjuro's sake bowl) included;
* every drawing's stored pixels, in both costumes, are its picture converted
  to the console palette (added drawings once took wrong colours from an
  overflowed palette).

Usage: check_samsho4_pose_repairs.py <build dir>   (writes pose-repair-checks.json there)
"""
import argparse, json, pickle, struct, sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
import build_samsho4 as build
from build_samsho4 import ROSTER
from samsho4_combat import FRAME_BYTES, clip, long, trace, word
from samsho4_pose_repairs import PROP_BANKS, _choose, _final_fields, _victory_fields, _with_prop


def rgb(p):
    return np.stack((((p >> 7) & 30) | ((p >> 14) & 1), ((p >> 3) & 30) | ((p >> 13) & 1), ((p << 1) & 30) | ((p >> 12) & 1)), axis=-1)*255//31


def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('directory', type=Path); a = p.parse_args()
    out = a.directory.resolve(); base = ROOT/'build/arcade-captures'
    exp, fighters, _ = pickle.loads((out/'fighter-export.checkpoint.pkl').read_bytes())
    failures, cases = [], []
    for identity, (name, _) in enumerate(ROSTER):
        exp.directory = base/name; exp.movement = base/'movement'/name; exp.victory_directory = base/'victory'/name
        exp.knockdown_directory = base/'knockdown'/name; exp.final_victory_directory = base/'final-victory'/name
        exp.rising_directories = [base/'rising-reactions'/x/name for x in ('haohmaru', 'genjuro')]
        pointer = long(trace(base/name)[1][0][2], 0x4e)
        palettes = [np.fromfile(q, dtype='<u2', count=4096) for q in sorted((base/name).glob(f'1-{pointer:08x}-*.bin'))]
        exp.palette_source = next(q for q in palettes if np.unique(q[0x801:0x810]).size > 4 and np.unique(q[0xa01:0xa10]).size > 4)
        allowed = [{tuple(c) for c in rgb(exp.neo.zankuro_palettes[v*32:(v+1)*32] if name == 'zankuro' else
                                         exp.palette_source[(0xa00 if v else 0x800):(0xa00 if v else 0x800)+64])} for v in range(2)]
        start = exp.profiles[identity][0]

        def poses(relative):
            first, count = exp.clips[start+relative]
            return list(dict.fromkeys(struct.unpack_from('<H', exp.frames, n*FRAME_BYTES+1)[0] for n in range(first, first+count)))
        foreign = 0
        for label in ('FALL', 'KNOCKDOWN', 'KO'):
            for pose in poses(exp.names[label]):
                for v, pixels in enumerate(exp.art[pose][3]):
                    colors = {tuple(c) for c in pixels[:, :, :3][pixels[:, :, 3] > 0]}
                    if not colors <= allowed[v]:
                        foreign += 1
                        failures.append(f'{name} {label} pose {pose} costume {v}: {len(colors-allowed[v])} foreign colours')
        victory, hold = _victory_fields(exp, name)
        final, final_hold = _final_fields(exp)
        compared = 0
        for label, relative, fields in (('VICTORY', exp.names['VICTORY'], victory), ('VICTORY_HOLD', exp.names['VICTORY_HOLD'], hold),
                                        ('FINAL_VICTORY', exp.final_victories[identity], final), ('FINAL_HOLD', exp.final_holds[identity], final_hold)):
            drawn = [exp.art[pose] for pose in poses(relative)]
            pointers = list(dict.fromkeys(long(actor, 0x4e) for actor in fields))
            first, count = exp.clips[start+relative]
            durations = [exp.frames[n*FRAME_BYTES] for n in range(first, first+count)]
            if sum(durations) == len(fields):
                # A record covering fields of two drawings shows the one of most fields.
                pointers, position = [], 0
                for duration in durations:
                    span = [long(actor, 0x4e) for actor in fields[position:position+duration]];position += duration
                    pointers.append(max(set(span), key=span.count))
                pointers = list(dict.fromkeys(pointers))
            for pointer in pointers:
                art, path = _choose(exp, 1, pointer, False)
                if art is None:
                    continue
                if name in PROP_BANKS:
                    art = _with_prop(exp, art, path, PROP_BANKS[name]) or art
                compared += 1
                if not any(d[:3] == art[:3] and all(np.array_equal(x, y) for x, y in zip(d[3], art[3])) for d in drawn):
                    near = [d[:3] for d in drawn if d[0] == art[0]]
                    failures.append(f'{name} {label} {pointer:08x}: arcade {art[:3]} not drawn; same size drawn {near[:3]}')
        cases.append(dict(fighter=name, foreign_colour_poses=foreign, victory_poses_compared=compared))
        print(name, 'compared', compared, 'victory poses', 'foreign', foreign, flush=True)
    # Stored pixels against the pictures, converted as the build converts them.
    flat = pickle.loads(Path(json.loads((out/'graphics-source.json').read_text())['flat_cache']).read_bytes())[0]
    palette = np.frombuffer(flat[0], dtype=np.uint8).astype(np.uint16)
    console = build.palette_rgb(palette).astype(np.int32)
    sprite_offset = json.loads((build.BASE/'assets.json').read_text())['sprite_offset']
    heal = {p for row in getattr(exp, 'heal_fx', []) for a, b, _, _ in row for p in (a, b) if p != 65535}
    starts = np.cumsum([0]+[len(f) for f in fighters])
    wrong = 0
    for pose, art in enumerate(exp.art):
        record = flat[2][pose*14:pose*14+14]
        if pose in heal or record[7] & 8:
            continue  # Heal glows add their own ink; mirrored records share the stored picture.
        fighter = int(np.searchsorted(starts, pose, side='right'))-1
        address, (w, h) = int.from_bytes(record[:3], 'little')-sprite_offset, art[0]
        for costume, rgba in enumerate(art[3]):
            data = np.frombuffer(bytes(flat[4][fighter][costume][address:address+w*h//2]), dtype=np.uint8).reshape(h, w//2)
            stored = np.stack((data >> 4, data & 15), -1).reshape(h, w)
            want = build.nearest(rgba[:, :, :3], console[1:15])+1; want[rgba[:, :, 3] == 0] = 0
            if (stored != want).mean() > 0.01:
                wrong += 1
                if wrong <= 20:failures.append(f'pose {pose} ({ROSTER[fighter][0]}) costume {costume}: {(stored != want).mean():.0%} of pixels not the picture converted')
    if wrong > 20:failures.append(f'{wrong} drawings in all with pixels that are not their pictures converted')
    print('drawings with wrong stored pixels:', wrong)
    report = dict(cases=cases, wrong_pixel_drawings=wrong, failures=failures, passed=not failures, repairs=getattr(exp, 'pose_repair_report', None))
    (out/'pose-repair-checks.json').write_text(json.dumps(report, indent=1)+'\n')
    for f in failures[:40]:print('FAIL', f)
    print('PASS' if not failures else f'{len(failures)} failures')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':main()
