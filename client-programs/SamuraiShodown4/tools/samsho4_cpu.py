"""Choose each fighter's CPU special moves by playing them in the native engine.

Every command the pad accepts is entered the way the CPU enters it, against an
idle opponent at 41 distances. Commands that start a special move and deal
damage are kept, with the distances at which they connected. The result
(cpu-moves.json) becomes ss4_cpu_moves in samsho4_cpu_recovery.h, which the
metadata packer places in SPI RAM.

Usage: samsho4_cpu.py <build dir>
"""
import argparse, json, subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# Relative to the fighter's facing, as a numeric keypad. The last is the
# weapon deflect, which the CPU enters outside the table.
MOTIONS = ['623', '421', '236', '214', '41236', '63214', '641236', '252', '2', '2146']
DEFLECT = MOTIONS.index('2146')
RAPID = 15
SLOTS = 7  # The eighth script slot is the deflect.
BUTTONS = ['A', 'B', 'C', 'D', 'AB', 'AC', 'BD', 'CD']
SHOT, ANTIAIR, RAPID_FLAG = 16, 32, 64


def candidates():
    for motion in MOTIONS[:-1]:
        for button in BUTTONS:yield motion, button, 0
    for button in 'ABC':yield '', button, 1


def compile_probe(out):
    exe = out/'test-cpu'
    subprocess.run(['gcc', '-O2', '-std=gnu99', '-fpack-struct=1', '-ffunction-sections', '-fdata-sections', '-w',
                    '-DSAMSHO4_BUILD=1', '-I'+str(out), str(ROOT/'tools/test_samsho4_cpu.c'), '-Wl,--gc-sections',
                    '-o', str(exe)], check=True)
    return exe


def probe(exe, identity, motion, button, rapid):
    rows = json.loads(subprocess.check_output([str(exe), 'probe', str(identity), motion or '5', button, str(rapid)]))
    cast = [r for r in rows if r[1]]
    if not cast:return None
    hits = [r[0] for r in rows if r[4]]
    if not hits:return None
    return dict(motion=motion, button=button, rapid=rapid, state=cast[0][2], strength=cast[0][3],
                near=min(hits), far=max(hits), damage=max(r[4] for r in rows), shot=any(r[6] for r in rows),
                cast_everywhere=len(cast) == len(rows))


def choose(found):
    """At most SLOTS moves: the best damage at each range, then the rest."""
    unique = {}
    for move in found:
        key = (move['state'], move['strength'])
        if key not in unique or len(move['button']) < len(unique[key]['button']):unique[key] = move
    moves = sorted(unique.values(), key=lambda m:(-m['damage'], m['near']))
    chosen = []
    for low, high in ((0, 30), (30, 70), (70, 130), (130, 241)):
        best = next((m for m in moves if m['near'] <= high and m['far'] >= low and m not in chosen), None)
        if best and len(chosen) < SLOTS:chosen.append(best)
    for move in moves:
        if len(chosen) < SLOTS and move not in chosen:chosen.append(move)
    return sorted(chosen, key=lambda m:(m['near'], -m['damage']))


def measure(out):
    out = Path(out); exe = compile_probe(out)
    from build_samsho4 import ROSTER
    names = [n for n, _ in ROSTER]
    jobs = [(i, c) for i in range(len(names)) for c in candidates()]
    with ThreadPoolExecutor(8) as pool:
        results = list(pool.map(lambda job:(job[0], probe(exe, job[0], *job[1])), jobs))
    table = {}
    for identity, name in enumerate(names):
        found = [r for i, r in results if i == identity and r and r['cast_everywhere']]
        table[name] = choose(found)
    (out/'cpu-moves.json').write_text(json.dumps(table, indent=1)+'\n')
    return table


def pad(direction, buttons=''):
    """A CPU pad code: A B C D from 1, then 16 up, 32 down, 64 away, 128 toward."""
    d = int(direction)
    code = (128 if d in (3, 6, 9) else 0)|(64 if d in (1, 4, 7) else 0)|(32 if d <= 3 else 0)|(16 if d >= 7 else 0)
    return code|sum(1 << 'ABCD'.index(b) for b in buttons)


def tables(out):
    """C declarations of the CPU move tables, or empty ones before measuring."""
    from build_samsho4 import ROSTER
    path = Path(out)/'cpu-moves.json'
    data = json.loads(path.read_text()) if path.exists() else {}
    rows = []
    for name, _ in ROSTER:
        row = []
        for move in data.get(name, [])[:SLOTS]:
            buttons = pad('5', move['button'])
            flags = (SHOT if move['shot'] else 0)|(RAPID_FLAG if move['rapid'] else 0)
            if move['motion'] == '623' and move['near'] <= 30 and not move['shot']:flags |= ANTIAIR
            row.append([RAPID if move['rapid'] else MOTIONS.index(move['motion']), buttons|flags, move['near'], move['far']])
        row += [[255, 0, 255, 0]]*(SLOTS-len(row))
        rows.append(row)
    digits = [[pad(c) for c in m]+[255]*(6-len(m)) for m in MOTIONS]  # 255 ends a command.
    # Neutral choices by range (far, middle, close) and roll: pad code, fields held.
    neutral = [[(pad('6'), 4)]*3+[(pad('9'), 4), (pad('4'), 4), (pad('2'), 8), (0, 8), (pad('2'), 8)],
               [(pad('4'), 5), (pad('2'), 5), (0, 5)]+[(pad('5', 'BC'[n & 1]), 0) for n in range(5)],
               [(pad('4'), 5), (pad('2'), 5), (0, 5)]+[(pad('5', 'AB'[n & 1]), 0) for n in range(4)]+[(pad('2', 'D'), 0)]]
    c = lambda v:json.dumps(v).replace('[', '{').replace(']', '}')
    return ('/* Measured CPU commands: motion, buttons|16 shot|32 anti-air|64 rapid, nearest and\n'
            ' * farthest connecting distance. See cpu-moves.json and tools/samsho4_cpu.py. */\n'
            f'#define SS4_CPU_SLOTS {SLOTS}\n#define SS4_CPU_DEFLECT_MOTION {DEFLECT}\n'
            f'static const uint8_t ss4_cpu_moves[][{SLOTS}][4] FLASH={c(rows)};\n'
            f'static const uint8_t ss4_cpu_motions[][6] FLASH={c(digits)};\n'
            f'static const uint8_t ss4_cpu_neutral[3][8][2] FLASH={c(neutral)};\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('directory', type=Path); a = p.parse_args()
    import sys; sys.path.insert(0, str(ROOT/'tools'))
    from samsho4_cpu_recovery import generate
    generate(a.directory); table = measure(a.directory); generate(a.directory)
    for name, moves in table.items():
        print(name, [(m['motion'] or 'mash', m['button'], m['near'], m['far'], m['damage']) for m in moves])
