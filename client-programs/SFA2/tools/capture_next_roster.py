"""Capture source evidence for the next roster expansion; never publish a ROM."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
ROSTER = [('birdie', 8), ('akuma', 2), ('zangief', 16)]
ROM = 'assets/Street Fighter Alpha 2 (USA).sfc'

def capture(name, count, start, a, b, mode, *extra):
    folder = ROOT / 'build/reference-timing' / name
    folder.mkdir(parents=True, exist_ok=True)
    subprocess.run([str(ROOT/'build/capture-expanded.exe'), ROM, str(folder),
                    str(count), str(start), str(a), str(b), mode, *extra],
                   cwd=ROOT, check=True)

if __name__ == '__main__':
    for name, identity in ROSTER:
        print('Capturing', name, flush=True)
        capture(name+'-normals', 2400+30*360, 2400, identity, 0, '--sagat', '0')
        capture('reactions-'+name, 2650, 2400, 0, identity, '--reactions', '0')
        capture('celebrate-'+str(identity), 4000, 0, identity, 0, '--presentation')
        capture('stage-'+name, 2401, 2400, 0, identity, '--presentation')
        capture('vs-'+name, 1760, 1400, identity, 0, '--presentation')
