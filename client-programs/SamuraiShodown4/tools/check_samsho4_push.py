"""Check the Rage Explosion's push against the arcade.

For every fighter, the arcade captures in build/arcade-captures have it
explode at 35 pixels (explosion-push-close) and at 155 pixels
(explosion-push) from an idle opponent of the same fighter. The port must
blow the opponent away exactly when the arcade does, on the same field after
the command (within one), for as long, over the same distance (within two
engine pixels), without damage, and stand it again afterwards.
"""
import argparse, json, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from build_samsho4 import ROSTER
from samsho4_combat import action, trace, word

CASES = (('explosion-push-close', 35), ('explosion-push', 155))


def arcade(folder, name):
    rows = trace(ROOT/'build/arcade-captures'/folder/name, 1)[1]
    start = next(t for t, _, a, _ in rows if action(a) == 0x2df)
    blown = [t for t, _, a, b in rows if t > start and action(b) == 0x269]
    if not blown:return dict(pushed=-1)
    first, last = blown[0], blown[-1]
    place = {t: word(b, 0x2e, True) for t, _, a, b in rows}
    return dict(pushed=first-start, fields=last-first+1, slide=place[last]-place[first-1],
                gap=place[start]-word(next(a for t, _, a, _ in rows if t == start), 0x2e, True))


def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('directory', type=Path); a = p.parse_args()
    out = a.directory.resolve(); exe = out/'test-push'
    subprocess.run(['gcc', '-O2', '-g', '-fsanitize=address,undefined', '-fno-sanitize=alignment', '-std=gnu99', '-fpack-struct=1',
                    '-ffunction-sections', '-fdata-sections', '-w', '-DSAMSHO4_BUILD=1', '-I'+str(out),
                    str(ROOT/'tools/test_samsho4_push.c'), '-Wl,--gc-sections', '-o', str(exe)], check=True)
    jobs = [(n, name, folder, gap) for n, (name, _) in enumerate(ROSTER) for folder, gap in CASES]

    def run(job):
        n, name, folder, gap = job
        reference = arcade(folder, name)
        port = json.loads(subprocess.check_output([str(exe), 'push', str(n), str(reference.get('gap', gap)//2)]))
        return dict(fighter=name, case=folder, arcade=reference, port=port)

    with ThreadPoolExecutor(8) as pool:rows = list(pool.map(run, jobs))
    failures = [];pushes = 0
    for r in rows:
        tag, ref, got = f"{r['fighter']} {r['case']}", r['arcade'], r['port']
        if not got['exploded']:failures.append(f'{tag}: no Explosion');continue
        if (ref['pushed'] < 0) != (got['pushed'] < 0):
            failures.append(f"{tag}: pushed at {got['pushed']}, arcade at {ref['pushed']}");continue
        if ref['pushed'] < 0:continue
        pushes += 1
        if abs(got['pushed']-ref['pushed']) > 1:failures.append(f"{tag}: pushed at field {got['pushed']}, arcade at {ref['pushed']}")
        if abs(got['fields']-ref['fields']) > 1:failures.append(f"{tag}: blown for {got['fields']} fields, arcade {ref['fields']}")
        if abs(got['slide']-ref['slide']/2) > 2:failures.append(f"{tag}: slid {got['slide']}, arcade {ref['slide']/2}")
        if got['damage']:failures.append(f"{tag}: the push dealt {got['damage']} damage")
        if not got['stood']:failures.append(f'{tag}: the opponent did not stand again')
    if pushes < len(ROSTER):failures.append(f'only {pushes} pushes')
    (out/'push-checks.json').write_text(json.dumps(dict(rows=rows, failures=failures, passed=not failures), indent=1)+'\n')
    print(f'{len(rows)} Explosions, {pushes} pushes')
    for f in failures:print('FAIL', f)
    print('PASS' if not failures else f'{len(failures)} failures')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':main()
