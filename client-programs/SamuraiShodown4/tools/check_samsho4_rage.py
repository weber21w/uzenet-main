"""Check the Rage Explosion and Issen on the native build of the production simulation.

For every fighter, at several lives and waits after the Explosion animation:
the Explosion starts once a match and lasts the arcade's fields for that life
(ROM table 0x5adc6), holds through its animation, then drains while Ready;
Issen starts only during it, deals the arcade's damage for the gauge left
(ROM table 0x5ae66) and ends it; afterwards a second Explosion is refused and
taking hits fills no gauge. Issen's damage at full life, 30 fields after the
animation, is also compared with the arcade capture of each fighter.

Usage: check_samsho4_rage.py <build dir>   (writes rage-checks.json there)
"""
import argparse, json, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from build_samsho4 import ROSTER
from samsho4_arts import EXPLOSION_GAUGE, issen_damage

SS4_G_ART = 34
LIVES = (252, 200, 150, 100, 60, 30, 8)
WAITS = (0, 30, 100, 400)


def compile_test(out):
    exe = out/'test-rage'
    subprocess.run(['gcc', '-O2', '-g', '-fsanitize=address,undefined', '-fno-sanitize=alignment', '-std=gnu99', '-fpack-struct=1',
                    '-ffunction-sections', '-fdata-sections', '-w', '-DSAMSHO4_BUILD=1', '-I'+str(out),
                    str(ROOT/'tools/test_samsho4_rage.c'), '-Wl,--gc-sections', '-o', str(exe)], check=True)
    return exe


def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('directory', type=Path); a = p.parse_args()
    out = a.directory.resolve(); exe = compile_test(out); damage_table = issen_damage()
    reference = json.loads((out/'special-move-reference.json').read_text())
    jobs = [(i, name, (i+1) % len(ROSTER), life, wait) for i, (name, _) in enumerate(ROSTER) for life in LIVES for wait in WAITS]

    def run(job):
        identity, name, opponent, life, wait = job
        row = json.loads(subprocess.check_output([str(exe), 'explode', *map(str, (identity, opponent, life, wait, 20))]))
        return dict(fighter=name, life=life, wait=wait, **row)

    with ThreadPoolExecutor(8) as pool:rows = list(pool.map(run, jobs))
    failures = []
    for r in rows:
        tag = f"{r['fighter']} life {r['life']} wait {r['wait']}"
        length = (EXPLOSION_GAUGE[r['life'] >> 4]+1)*2
        expect = lambda ok, what:ok or failures.append(f'{tag}: {what} {r}')
        expect(r['exploded'] and r['flag'], 'no Explosion')
        expect(r['length'] == length, f'length {r["length"]}, arcade {length}')
        expect(r['held'] >= length-1, 'gauge drained during the animation')  # Ready on its last field.
        expect(abs(r['before']-max(0, length-1-r['wait'])) <= 1, 'gauge drain')
        if r['before'] > 1:
            want = {damage_table[r['before'] >> 5], damage_table[(r['before']-1) >> 5]}
            expect(r['issen'], 'Issen refused during the Explosion')
            expect(r['damage'] in want, f'Issen damage {r["damage"]}, arcade {sorted(want)}')
        else:
            expect(r['damage'] != damage_table[0] or not r['issen'], 'Issen after the Explosion ended')
        expect(r['after'] == 0, 'Explosion still running after Issen')
        expect(not r['again'], 'second Explosion allowed')
        expect(r['gauge'] == 0, 'gauge filled after the Explosion')
        expect(r['struck'] > 0, 'test slash missed')
    # The arcade capture: full life, B+C+D 30 fields after the animation.
    arcade = {}
    for r in rows:
        if r['life'] == 252 and r['wait'] == 30:
            hits = reference[r['fighter']].get('issen_BCD', {}).get('hits') or []
            arcade[r['fighter']] = (r['damage'], sum(h[1] for h in hits))
            if abs(r['damage']-arcade[r['fighter']][1]) > 8:failures.append(f"{r['fighter']}: Issen {r['damage']}, arcade capture {arcade[r['fighter']][1]}")
    (out/'rage-checks.json').write_text(json.dumps(dict(rows=rows, arcade=arcade, failures=failures), indent=1)+'\n')
    print(f'{len(rows)} cases; Issen at full life (port, arcade):', arcade)
    for f in failures[:40]:print('FAIL', f)
    print('PASS' if not failures else f'{len(failures)} failures')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':main()
