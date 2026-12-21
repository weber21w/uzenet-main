"""Play the weapon actions, the dropped-weapon flights, discard, pickup and
the bare-handed normals in the native engine and compare them with the
arcade references in the build. Usage: check_samsho4_weapons.py <build dir>"""
import argparse, json, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from build_samsho4 import ROSTER

G_B, G_DOWN, G_A, G_X, G_Y = 1, 32, 256, 512, 2
BUTTONS = {'A': G_B, 'B': G_Y, 'C': G_X, 'D': G_A}  # engine bits after GameController
UNARMED, DROPPED = 1, 2


def compile_test(out, root):
    exe = out/'test-weapons'
    subprocess.run(['gcc', '-O2', '-g', '-fsanitize=address,undefined', '-fno-sanitize=alignment', '-std=gnu99', '-fpack-struct=1',
                    '-ffunction-sections', '-fdata-sections', '-w', '-DSAMSHO4_BUILD=1', '-I'+str(out),
                    str(root/'tools/test_samsho4_weapons.c'), '-Wl,--gc-sections', '-o', str(exe)], check=True)
    return exe


def run(exe, *args):
    p = subprocess.run([str(exe), *map(str, args)], capture_output=True, text=True)
    if p.returncode or p.stderr.replace('origin','').strip(' 0123456789\n'):return None, (p.stderr.strip() or f'exit {p.returncode}')[-300:]
    return json.loads(p.stdout), None


def runs(trace, clip):
    """(pose, fields) runs while the given clip plays from field 0."""
    out = []
    for f in trace:
        if f[2] != clip:break
        if out and out[-1][0] == f[5]:out[-1][1] += 1
        else:out.append([f[5], 1])
    return out


def expected(poses, durations):
    out = []
    for p, d in zip(poses, durations):
        if out and out[-1][0] == p:out[-1][1] += d
        else:out.append([p, d])
    return out


def check_fighter(exe, ident, name, ref, bare_ref):
    errors, count, skipped = [], 0, []
    def fail(*a):errors.append(' '.join(map(str, (name,)+a)))
    for face in (0, 1):
        for act in ref['actions']:
            kind = act['kind']; count += 1
            t, err = run(exe, 'resource', ident, face, 0, kind)
            if err:fail('kind', kind, 'face', face, err); continue
            clip = t[0][2]; got = runs(t, clip); want = expected(act['poses'], act['durations'])
            # The last pose may be cut by the state change that ends the clip.
            if got[:-1] != want[:-1] or got[-1][0] != want[-1][0]:fail('kind', kind, 'face', face, 'poses', got, 'arcade', want)
            path = next((p for p in ref['paths'] if p['kind'] == kind), None)
            if path:
                first = path['fields'][0]['tick'] - act['start']
                drawn = [(f[0], f[10], f[11]) for f in t if f[10] != 65535]
                if not drawn or drawn[0][0] != first:fail('kind', kind, 'face', face, 'weapon appears at', drawn[:1], 'arcade', first); continue
                for field in path['fields']:
                    n = field['tick'] - act['start']
                    if n >= len(t):break
                    if t[n][10] != field['pose']:fail('kind', kind, 'face', face, 'flight pose at', n, t[n][10], 'arcade', field['pose']); break
                # Horizontal travel, facing forward: arcade pixels are half-pixels
                # here. The effect offset is already relative to the facing.
                # Compare two fields with the same drawing, so its origin cancels.
                a = path['fields']; n0 = a[0]['tick']-act['start']
                last = [f for f in a if f['pose'] == a[0]['pose'] and f['tick']-act['start'] < len(t)][-1]
                n1 = last['tick']-act['start']; travel = last['x'] - a[0]['x']
                if path['reverse']:travel = -travel
                moved = (t[n1][11] - t[n0][11]) + (t[n1][7] - t[n0][7])*(-1 if face else 1)
                if abs(moved*2 - travel) > 6:fail('kind', kind, 'face', face, 'flight travel', moved*2, 'arcade', travel)
                if not t[-1][3] & DROPPED:fail('kind', kind, 'face', face, 'weapon not left on the ground', t[-1][3])
        # Discard by pressing L three times.
        t, err = run(exe, 'discard', ident, face, 0, 0); count += 1
        if err:fail('discard face', face, err)
        elif not any(f[4] == 6 for f in t) or (t[-1][3] & (UNARMED|DROPPED)) != UNARMED|DROPPED:fail('discard face', face, 'flags', t[-1][3])
        # Pick it up again from either side of the blade.
        for side in (-10, 0, 10):
            t, err = run(exe, 'pickup', ident, face, 0, side); count += 1
            if err:fail('pickup face', face, side, err); continue
            if not t or t[0][4] != 7:fail('pickup face', face, side, 'did not start', t[:1]); continue
            if t[-1][3] & (UNARMED|DROPPED):fail('pickup face', face, side, 'still bare', t[-1][3])
    # Bare normals: the clip each button gives while bare is the arcade alias
    # of the one it gives armed, and plays the arcade's poses.
    aliases = {}
    for a in bare_ref['aliases']:aliases.setdefault(a['primary'], a)
    for face in (0, 1):
        for crouch in (0, G_DOWN):
            for label, button in list(BUTTONS.items()) + [('AB', G_B|G_Y), ('CD', G_X|G_A)]:
                mask = button | crouch; count += 1
                armed, e1 = run(exe, 'press', ident, face, 0, mask)
                bare, e2 = run(exe, 'press', ident, face, 1, mask)
                if e1 or e2:fail('bare', label, crouch, face, e1 or e2); continue
                start = next((i for i, f in enumerate(armed) if f[2] not in (0,)), None)
                if start is None:continue
                a_clip = armed[start][2]; alias = aliases.get(a_clip)
                if alias is None:skipped.append((label, crouch, a_clip)); continue
                # The clip number stays; ss4_unarmed_map swaps the data behind it.
                b = next((i for i, f in enumerate(bare) if f[2] not in (0,)), None)
                if b is None or bare[b][2] != a_clip:
                    fail('bare', label, 'crouch' if crouch else 'stand', 'face', face, 'clip', bare[b][2] if b is not None else None, 'armed', a_clip); continue
                got = runs(bare[b:], a_clip); want = expected(alias['poses'], alias['durations'])
                if got[:-1] != want[:-1] or not got or got[-1][0] != want[-1][0]:
                    fail('bare', label, 'crouch' if crouch else 'stand', 'face', face, 'poses', got, 'arcade', want)
    return name, count, errors, skipped


def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('directory', type=Path); p.add_argument('--fighter'); a = p.parse_args()
    out = a.directory.resolve(); root = Path(__file__).resolve().parents[1]; exe = compile_test(out, root)
    ref = json.loads((out/'weapon-reference.json').read_text()); bare = json.loads((out/'unarmed-reference.json').read_text())
    names = [n for n, _ in ROSTER if n in ref and (not a.fighter or n == a.fighter)]
    ident = {n: i for i, (n, _) in enumerate(ROSTER)}
    with ThreadPoolExecutor(8) as pool:
        results = list(pool.map(lambda n: check_fighter(exe, ident[n], n, ref[n], bare[n]), names))
    total = sum(r[1] for r in results); bad = [e for r in results for e in r[2]]
    skipped = sum(len(r[3]) for r in results)
    for e in bad:print(e[:600])
    print(json.dumps(dict(passed=not bad, cases=total, failures=len(bad), bare_without_alias=skipped)))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':main()
