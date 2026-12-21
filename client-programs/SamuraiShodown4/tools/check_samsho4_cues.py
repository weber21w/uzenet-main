"""Check the original combination, weapon, bare-handed and special-move cast cues.

In the arcade each combination node, weapon action (deflect, discard, pickup
and the rest), bare-handed attack and special move plays its own sounds,
captured as one cue per action (samsho4_combo_sound, samsho4_art_sound). On the native build: starting each of
them must request exactly its exported cue, that many fields after the start
as the arcade delayed it, and the exported request and delay must match the
reports the cue exporter wrote from the captures. The console check
check_samsho4_cues_avr.py confirms the cue clips sit where the engine reads them.

Usage: check_samsho4_cues.py <build dir>   (writes cue-checks.json there)
"""
import argparse, json, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from build_samsho4 import ROSTER


def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('directory', type=Path); a = p.parse_args()
    out = a.directory.resolve(); exe = out/'test-cues'
    subprocess.run(['gcc', '-O2', '-g', '-fsanitize=address,undefined', '-fno-sanitize=alignment', '-std=gnu99', '-fpack-struct=1',
                    '-ffunction-sections', '-fdata-sections', '-w', '-DSAMSHO4_BUILD=1', '-I'+str(out),
                    str(ROOT/'tools/test_samsho4_cues.c'), '-Wl,--gc-sections', '-o', str(exe)], check=True)
    names = [n for n, _ in ROSTER]
    mechanics = json.loads((out/'weapon-unarmed-sound-reference.json').read_text())
    combos = json.loads((out/'combo-sound-reference.json').read_text())['combinations']
    # The cue report lists the available nodes only, standing B variants last.
    proof = json.loads((out/'combo-reference.json').read_text())
    for name, report in combos.items():
        nodes = proof[name]['nodes']+proof[name]['alternate_nodes'];it = iter(report)
        combos[name] = [next(it) if node.get('available') is not False else None for node in nodes]
    jobs = [(m, f, n) for f in range(len(names)) for m, count in
            (('combo', 27), ('weapon', 9), ('bare', 12), ('system', 4), ('dash', 4), ('victory', 2)) for n in range(count)]
    # Special moves: global art and direct special indexes, in the exporter's order.
    arts = json.loads((out/'art-sound-reference.json').read_text()) if (out/'art-sound-reference.json').exists() else {}
    art_cues, direct_cues = [], []
    for f, name in enumerate(names):
        for move in arts.get(name, {}).get('moves', []):
            (direct_cues if move['move'].startswith('direct ') else art_cues).append((f, move))
    jobs += [('art', f, n) for n, (f, _) in enumerate(art_cues)]
    direct_cues = {move['index']: (f, move) for f, move in direct_cues}
    jobs += [('direct', f, n) for n, (f, _) in direct_cues.items()]
    # Each contact of a landed bare-handed attack: its own impact cue, a
    # third contact included.
    jobs += [('impact', f, n) for f in range(len(names)) for n in range(12)]

    def run(job):
        m, f, n = job
        return job, json.loads(subprocess.check_output([str(exe), m, str(f), str(n)]))

    with ThreadPoolExecutor(8) as pool:results = list(pool.map(run, jobs))
    failures, rows, cues = [], [], 0
    thirds = 0
    for (m, f, n), r in results:
        name = names[f]; tag = f'{name} {m} {n}'
        if r is None:continue
        if m == 'impact':
            if name not in mechanics:continue
            row = mechanics[name]['unarmed'][n]
            third = mechanics[name].get('third', {}).get(str(n))
            expected = [c for c in (row[2], row[3], third) if c][:len(r['impacts'])]
            if [c for _, c in r['impacts']] != expected:
                failures.append(f'{tag}: impact cues {r["impacts"]}, expected {expected}')
            thirds += third is not None and len(r['impacts']) == 3
            rows.append(dict(fighter=name, mode=m, index=n, **r))
            continue
        # The exporter's reports, from the arcade captures.
        if m in ('art', 'direct'):
            expected = (art_cues if m == 'art' else direct_cues)[n][1]['cue']
        elif m == 'combo':
            report = combos[name][n]
            expected = [report['cast'], report['delay']] if report else None
        elif m == 'weapon':expected = mechanics[name]['weapon'][n] if name in mechanics else None
        elif m == 'victory':expected = mechanics[name]['victory'][n] if name in mechanics else None
        else:
            index = n+16 if m == 'system' else n+20 if m == 'dash' else n
            expected = mechanics[name]['unarmed'][index][:2] if name in mechanics else None
        if expected is not None and [r['request'], r['delay']] != list(expected):
            failures.append(f'{tag}: table {r["request"]},{r["delay"]} but the exporter reported {expected}')
        want = [[r['delay']-1, r['request']]] if r['request'] else []
        if r['cues'] != want:failures.append(f'{tag}: cues {r["cues"]}, expected {want}')
        cues += bool(r['request'])
        rows.append(dict(fighter=name, mode=m, index=n, **r))
    if cues < 300:failures.append(f'only {cues} cues exercised')
    third_count = sum(len(v.get('third', {})) for v in mechanics.values())
    if thirds != third_count:failures.append(f'{thirds} of {third_count} third contacts played their cue')
    (out/'cue-checks.json').write_text(json.dumps(dict(rows=rows, failures=failures, passed=not failures), indent=1)+'\n')
    print(f'{len(rows)} actions, {cues} cues, {thirds} third contacts')
    for f in failures[:40]:print('FAIL', f)
    print('PASS' if not failures else f'{len(failures)} failures')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
