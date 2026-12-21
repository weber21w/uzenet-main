"""Check the loser's collapse after a final-round finish-ready stall.

In the arcade a loser left in the finish-ready stall ("Conclusion") without a
Slash No Contest stands about 240 fields and then collapses; the captures of
every fighter but Zankuro show it. For every loser and three winners, on the
native build: a final blow that stalls the loser must start the collapse
clip when the round delay runs out, end with the loser lying still and give
the winner the victory pose; entering the No Contest instead must run it
without the collapse. The collapse clips must begin at the arcade's field,
and the winner must take the victory pose within two fields of the arcade.

Usage: check_samsho4_collapse.py <build dir>   (writes collapse-checks.json there)
"""
import argparse, json, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from build_samsho4 import ROSTER
from samsho4_collapse import START


def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('directory', type=Path); a = p.parse_args()
    out = a.directory.resolve(); exe = out/'test-collapse'
    subprocess.run(['gcc', '-O2', '-g', '-fsanitize=address,undefined', '-fno-sanitize=alignment', '-std=gnu99', '-fpack-struct=1',
                    '-ffunction-sections', '-fdata-sections', '-w', '-DSAMSHO4_BUILD=1', '-I'+str(out),
                    str(ROOT/'tools/test_samsho4_collapse.c'), '-Wl,--gc-sections', '-o', str(exe)], check=True)
    names = [n for n, _ in ROSTER]
    reference = json.loads((out/'collapse-reference.json').read_text())
    header = (out/'samsho4_combat_data.h').read_text()
    reactions = json.loads('['+re.search(r'ss4_execution_reactions\[\]\[13\]\[2\] FLASH=\{(.*?)\};', header, re.S)[1].replace('{', '[').replace('}', ']')+']')
    jobs = [(w, l, nc) for l in range(len(names)) for w in sorted({0, 1, (l+5) % len(names)}) for nc in (0, 1)]

    def run(job):
        w, l, nc = job
        row = json.loads(subprocess.check_output([str(exe), 'stall', str(w), str(l), str(nc)]))
        return dict(winner=names[w], loser=names[l], no_contest=nc, **row)

    with ThreadPoolExecutor(8) as pool:rows = list(pool.map(run, jobs))
    failures = []
    for name in names:
        r = reference.get(name)
        if name != 'zankuro' and not r:failures.append(f'{name}: no collapse clip although the arcade collapses')
        if r and not START < r['collapse'] <= START+40:failures.append(f'{name}: arcade collapse at {r["collapse"]}')
    stalls = 0
    for r in rows:
        tag = f"{r['winner']} beats {r['loser']}{' with No Contest' if r['no_contest'] else ''}"
        if not r.get('stall', 1):continue
        stalls += 1
        possible = reactions[names.index(r['loser'])][names.index(r['winner'])][0] != 255 and r['ready'] == 2
        if r['no_contest'] and possible:
            if not r['executed']:failures.append(f'{tag}: the No Contest did not run {r}')
            if r['collapse_delay'] >= 0:failures.append(f'{tag}: collapsed after the No Contest {r}')
            continue
        if r['collapse_clip'] == 65535:
            if reference.get(r['loser']):failures.append(f'{tag}: no collapse clip {r}')
            continue
        if r['collapse_delay'] not in (1, 2):failures.append(f'{tag}: collapse began at round delay {r["collapse_delay"]} {r}')
        if not r['collapsed'] or not r['lying']:failures.append(f'{tag}: loser not lying at the end of the collapse {r}')
        if r['victory'] < 0:failures.append(f'{tag}: no victory pose {r}')
        # The winner holds its stance until the arcade winner's victory field.
        elif r['ready'] == 2 and abs(r['victory']-reference[r['loser']]['victory']) > 2:
            failures.append(f"{tag}: victory pose at field {r['victory']}, arcade at {reference[r['loser']]['victory']}")
    if stalls < len(names):failures.append(f'only {stalls} stalls reached')
    (out/'collapse-checks.json').write_text(json.dumps(dict(rows=rows, failures=failures, passed=not failures), indent=1)+'\n')
    print(f'{len(rows)} finishes, {stalls} stalls')
    for f in failures[:40]:print('FAIL', f)
    print('PASS' if not failures else f'{len(failures)} failures')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':main()
