"""Check the CPU opponent on the native build of the production simulation.

1. Every special move in the CPU's table, entered by the CPU's own command
   player, starts and connects at the distance it was measured for, and the
   weapon deflect starts.
2. Matches against scripted players for each fighter and ladder level: the CPU
   finishes the match, uses special moves, guards, uses the C+D combination
   and the deflect, picks its weapon up after losing it, uses the Rage
   Explosion (once a match at most) and Issen from level 1, and wins more
   often further up the ladder.

Usage: check_samsho4_cpu.py <build dir>   (writes cpu-checks.json there)
"""
import argparse, collections, itertools, json, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from build_samsho4 import ROSTER
from samsho4_cpu import compile_probe, SLOTS

G_FIREBALL, G_UPPERCUT, SS4_G_WEAPON, SS4_G_ART = 8, 9, 32, 34


def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('directory', type=Path); a = p.parse_args()
    out = a.directory.resolve(); exe = compile_probe(out)
    table = json.loads((out/'cpu-moves.json').read_text())
    run = lambda *args:json.loads(subprocess.check_output([str(exe), *map(str, args)]))
    failures = []

    # 1. The command player enters every move in the table.
    scripts = []
    for identity, (name, _) in enumerate(ROSTER):
        moves = table[name]
        if not moves:failures.append(f'{name}: no CPU special moves')
        for slot, move in enumerate(moves[:SLOTS]):
            distance = max(move['near'], min(move['far'], 30))
            state, strength, damage, fields = run('script', identity, slot, distance)
            ok = state in (G_FIREBALL, G_UPPERCUT, SS4_G_ART) and damage > 0
            scripts.append(dict(fighter=name, slot=slot, motion=move['motion'] or 'rapid', button=move['button'],
                                distance=distance, state=state, strength=strength, damage=damage, passed=ok))
            if not ok:failures.append(f'{name} slot {slot}: state {state} damage {damage}')
        state, _, _, _ = run('script', identity, SLOTS, 30)
        if state != SS4_G_WEAPON:failures.append(f'{name}: deflect did not start')

    # 2. Matches. Each fighter meets the fighter three places on, eight seeds.
    fighters = range(len(ROSTER))
    jobs = list(itertools.product(fighters, (2, 3), (0, 3, 7), range(1, 9)))
    jobs += [(f, human, 3, s) for f in fighters for human in (10, 12) for s in (1, 2)]
    def match(job):
        f, human, level, seed = job
        return job, run('match', f, (f+3) % len(ROSTER), seed, level, 30000, human)
    with ThreadPoolExecutor(8) as pool:results = list(pool.map(match, jobs))
    totals = collections.defaultdict(collections.Counter)
    for (f, human, level, seed), d in results:
        if not d['over']:failures.append(f'{ROSTER[f][0]} human {human} level {level} seed {seed}: match did not end')
        key = f'disarmed-human{human-10}' if human >= 10 else f'human{human}-level{level}'
        t = totals[key]; t['matches'] += 1; t['cpu_won'] += d['cpu_wins'] > d['human_wins']
        for k in ('explosions', 'issens', 'arts', 'guards', 'combos', 'deflects', 'pickups', 'jumps', 'hits_given', 'hits_taken'):t[k] += d[k]
    summary = {k:{**v, 'win_rate':round(v['cpu_won']/v['matches'], 3)} for k, v in sorted(totals.items())}
    def need(cond, text):
        if not cond:failures.append(text)
    for level in (0, 3, 7):
        for human in (2, 3):
            t = summary[f'human{human}-level{level}']
            need(t['arts'] >= t['matches']*(3 if level else 1), f'human {human} level {level}: too few special moves')
            need(t['guards'] >= t['matches']*2, f'human {human} level {level}: too few guards')
    for human in (2, 3):
        need(summary[f'human{human}-level7']['combos'] > 0, f'human {human}: no C+D combinations at level 7')
        need(summary[f'human{human}-level7']['win_rate'] >= summary[f'human{human}-level0']['win_rate'],
             f'human {human}: level 7 wins less often than level 0')
    need(sum(summary[f'human{h}-level{l}']['deflects'] for h in (2, 3) for l in (3, 7)) > 0, 'no deflects')
    # The Rage Explosion, at most once a match, and Issen during it.
    for key, t in summary.items():need(t['explosions'] <= t['matches'], f'{key}: more than one Explosion a match')
    need(sum(summary[f'human{h}-level7']['explosions'] for h in (2, 3)) > 0, 'no Rage Explosions at level 7')
    need(sum(summary[f'human{h}-level7']['issens'] for h in (2, 3)) > 0, 'no Issen at level 7')
    need(sum(summary[f'human{h}-level0']['explosions'] for h in (2, 3)) == 0, 'Rage Explosions at level 0')
    # Against an idle player every disarmed CPU fetches its weapon; against
    # one who never stops swinging it may wait, and is only reported.
    need(summary['disarmed-human0']['pickups'] >= summary['disarmed-human0']['matches'], 'the disarmed CPU did not pick its weapon up')

    report = dict(passed=not failures, failures=failures, scripts=scripts, matches=summary)
    (out/'cpu-checks.json').write_text(json.dumps(report, indent=1)+'\n')
    for k, v in summary.items():
        print(k, 'win %.0f%%' % (100*v['win_rate']), ' '.join(f'{x} {v[x]/v["matches"]:.1f}' for x in
              ('hits_given', 'hits_taken', 'guards', 'arts', 'combos', 'deflects', 'pickups', 'jumps', 'explosions', 'issens')))
    print('scripts', sum(s['passed'] for s in scripts), 'of', len(scripts))
    print('passed' if not failures else 'FAILED:\n'+'\n'.join(failures))
    return 0 if not failures else 1


if __name__ == '__main__':sys.exit(main())
