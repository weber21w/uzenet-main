"""Play every exported special move in the native engine and compare the
damage with the arcade captures. Usage: check_samsho4_arts.py <build dir>"""
import argparse, json, subprocess
from pathlib import Path
from samsho4_specials import CHAINS, MOVES
from build_samsho4 import ROSTER


def compile_test(out, root):
    exe = out/'test-arts'
    subprocess.run(['gcc', '-O2', '-g', '-fsanitize=address,undefined', '-fno-sanitize=alignment', '-std=gnu99', '-fpack-struct=1', '-ffunction-sections',
                    '-fdata-sections', '-w', '-DSAMSHO4_BUILD=1', '-I'+str(out), str(root/'tools/test_samsho4_arts.c'),
                    '-Wl,--gc-sections', '-o', str(exe)], check=True)
    return exe


def main():
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('directory', type=Path)
    p.add_argument('--fighter'); p.add_argument('--verbose', action='store_true'); a = p.parse_args()
    out = a.directory.resolve(); root = Path(__file__).resolve().parents[1]; exe = compile_test(out, root)
    proof = json.loads((out/'special-move-reference.json').read_text()); names = [n for n, _ in ROSTER]
    number = 0; cases = []
    arts = {}
    for name in names:
        for key, value in proof[name].items():
            if isinstance(value, dict) and 'fields' in value:arts[name, key] = number; number += 1
    for identity, name in enumerate(names):
        if a.fighter and name != a.fighter:continue
        for move in MOVES[name]:
            for n, button in enumerate(move.buttons):
                key = f'{move.name}_{button}'; art = arts.get((name, key))
                if art is None:cases.append(dict(fighter=name, move=key, error='not exported')); continue
                chain = move.setup == 'chain'; press = ''.join(b for _, b in CHAINS[name, move.name][button]) if chain else button
                for port, face, guard in ((0, 0, 0), (0, 1, 0), (1, 1, 0), (1, 0, 0), (0, 0, 1), (0, 0, 2)):
                    run = subprocess.run([str(exe), *map(str, (identity, port, face, identity, move.gap(n), guard)),
                                          move.motion, press, move.setup, '0'], capture_output=True, text=True)
                    row = dict(fighter=name, move=key, expected_art=art, port=port, face=face, guard=guard,
                               arcade=proof[name][key].get('hits'), code=run.returncode)
                    if run.stdout:row.update(json.loads(run.stdout))
                    if chain and not guard and row.get('hits'):row['damage'] = row['hits'][-1][1]; row['links'] = len(row['hits'])-len(press)
                    if run.returncode not in (0, 4):row['error'] = run.stderr.strip()[:600]
                    cases.append(row)
    (out/'special-move-checks.json').write_text(json.dumps(cases, indent=1)+'\n')
    for c in cases:
        if c.get('error'):print('ERROR', c['fighter'], c['move'], c.get('port'), c.get('face'), c.get('guard'), c['error']); continue
        arcade = sum(h[1] for h in c['arcade'] or []); flags = []
        if not c['seen'] or c['art'] != c['expected_art']:flags.append(f"NOT-CAST art {c['art']}")
        if c['states'] != [0, 0]:flags.append(f"states {c['states']}")
        if not c['guard'] and abs(c['damage']-arcade) > 3:flags.append(f"damage {c['damage']} arcade {arcade}")
        if not c['guard'] and arcade and not c['damage']:flags.append(f'NO DAMAGE, arcade {arcade}')
        if c.get('links'):flags.append(f"{c['links']} slashes off")
        if c['guard'] and c['move'].startswith(('sanren_second', 'sanren_third')):flags = []
        if flags or a.verbose and not c['guard'] and not c['port'] and not c['face']:
            print(c['expected_art'], c['fighter'], c['move'], f"p{c['port']}f{c['face']}g{c['guard']}", '; '.join(flags) or 'ok',
                  'hits', c['hits'], 'arcade', c['arcade'], f"held{c['held']} shots{c['shots']} fx{c['effects']} rise{c['rise']} x{c['range']} n{c['seen']}")


if __name__ == '__main__':main()
