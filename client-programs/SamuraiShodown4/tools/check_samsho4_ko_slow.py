"""Check the knockout slowdown on the native build of the production simulation.

In the arcade a knockout freezes both fighters for about 26 fields and then
runs the game three fields in sixteen until field 200. The loser's knockout
clip was captured slowed, so the port slows only the winner. For every
fighter winning a first round, the winner's animation must advance in as many
fields between 40 and 190 after the knockout as the arcade's game logic does
in its victory capture of that fighter, and at full speed after 200. Final
rounds follow the arcade too: finishes that leave the loser in the
finish-ready stall, whose winners take their stance within 90 fields, are
not slowed.

Usage: check_samsho4_ko_slow.py <build dir>   (writes ko-slow-checks.json there)
"""
import argparse, json, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from build_samsho4 import ROSTER
from samsho4_combat import trace


def arcade_ticks(name):
    """Fields from 40 to 190 after the knockout in which the arcade's game logic ran."""
    rows = trace(ROOT/'build/arcade-captures/victory'/name, 1)[1]
    death = next(n[0] for o, n in zip(rows, rows[1:]) if o[1] > 0 and n[1] == 0)
    window = [r for r in rows if death+39 <= r[0] < death+190]
    # Each fighter's animation counter moves once per logic update.
    return max(sum(1 for p, r in zip(window, window[1:]) if p[side][0x52] != r[side][0x52]) for side in (2, 3))


def arcade_first(name):
    """The first six fields after the knockout in which the arcade winner's animation moved."""
    rows = trace(ROOT/'build/arcade-captures/victory'/name, 1)[1]
    death = next(n[0] for o, n in zip(rows, rows[1:]) if o[1] > 0 and n[1] == 0)
    window = [r for r in rows if death <= r[0] < death+190]
    return [r[0]-death for p, r in zip(window, window[1:]) if p[2][0x52] != r[2][0x52]][:6]


def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('directory', type=Path); a = p.parse_args()
    out = a.directory.resolve(); exe = out/'test-ko-slow'
    subprocess.run(['gcc', '-O2', '-g', '-fsanitize=address,undefined', '-fno-sanitize=alignment', '-std=gnu99', '-fpack-struct=1',
                    '-ffunction-sections', '-fdata-sections', '-w', '-DSAMSHO4_BUILD=1', '-I'+str(out),
                    str(ROOT/'tools/test_samsho4_ko_slow.c'), '-Wl,--gc-sections', '-o', str(exe)], check=True)
    header = (out/'samsho4_combat_data.h').read_text()
    after = list(map(int, re.search(r'ss4_final_victory_after\[\] FLASH=\{([^}]*)\}', header)[1].split(',')))
    jobs = [(w, (w+1) % len(ROSTER), final) for w in range(len(ROSTER)) for final in (0, 1)]

    def run(job):
        w, l, final = job
        row = json.loads(subprocess.check_output([str(exe), 'ko', str(w), str(l), str(final)]))
        return dict(winner=ROSTER[w][0], loser=ROSTER[l][0], final=final, **row)

    with ThreadPoolExecutor(8) as pool:rows = list(pool.map(run, jobs))
    ticks = {name: arcade_ticks(name) for name, _ in ROSTER}
    firsts = {name: arcade_first(name) for name, _ in ROSTER}
    failures = []
    for r in rows:
        tag = f"{r['winner']} beats {r['loser']}{' (final)' if r['final'] else ''}"
        # Finish-ready stalls (and the finishes that lead to them) run at full speed.
        slowed = not r['final'] or after[[n for n, _ in ROSTER].index(r['loser'])] >= 90 and not r['ready']
        r['arcade_ticks'] = ticks[r['winner']]
        if r['ko'] < 0:failures.append(f'{tag}: no knockout');continue
        if r['final_flag'] == slowed:failures.append(f'{tag}: final slowdown flag {r["final_flag"]}')
        if slowed and abs(r['winner_slow']-ticks[r['winner']]) > 3:
            failures.append(f"{tag}: winner moved in {r['winner_slow']} fields of the slowdown, arcade logic ran in {ticks[r['winner']]}")
        # The winner is frozen until field 26, then steps on the arcade's logic fields.
        moves = [e for e in r['first'] if e > 0]
        schedule = {e for e in range(26, 200) if (e*3+180) & 15 <= 2}
        if slowed and not r['final'] and (moves[:1] != [26] or not set(moves) <= schedule or not set(firsts[r['winner']]) <= schedule):
            failures.append(f"{tag}: winner first moved at {moves}, arcade at {firsts[r['winner']]}")
        if not slowed and r['winner_slow'] < 100:failures.append(f'{tag}: winner slowed in a finish the arcade plays at full speed')
        if r['winner_after'] < 50:failures.append(f'{tag}: winner still slow after field 200')
    (out/'ko-slow-checks.json').write_text(json.dumps(dict(rows=rows, failures=failures, passed=not failures), indent=1)+'\n')
    print(f'{len(rows)} knockouts; arcade logic fields in the slowdown:', ticks)
    for f in failures:print('FAIL', f)
    print('PASS' if not failures else f'{len(failures)} failures')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':main()
