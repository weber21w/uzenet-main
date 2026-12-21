"""Compile isolated flat/native runners and compare every gameplay/view frame."""
import argparse
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', default=os.environ.get('CC', 'gcc'))
    args = parser.parse_args()
    output = ROOT / 'generated' / 'parity'
    output.mkdir(parents=True, exist_ok=True)
    sources = [str(p) for p in sorted((ROOT / 'src').glob('*.c')) if p.name != 'main.c']
    sources.append(str(ROOT / 'tests/port_parity.c'))
    traces = []
    executables=[]
    for native in (0, 1):
        exe = output / ('native' if native else 'flat')
        if os.name == 'nt': exe = exe.with_suffix('.exe')
        executables.append(exe)
        subprocess.run([args.cc, '-std=c99', '-g', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-I' + str(ROOT / 'include'), f'-DJOUST_NATIVE_VIDEO={native}',
                        *sources, '-o', str(exe)], check=True, cwd=ROOT)
        result = subprocess.run([str(exe)], capture_output=True, cwd=ROOT)
        if result.returncode:
            raise SystemExit(result.stderr.decode(errors="replace"))
        traces.append(result.stdout.splitlines())
    if traces[0] != traces[1]:
        for i, (flat, native) in enumerate(zip(*traces)):
            if flat != native:
                dumps=[]
                for kind,exe in zip(('flat','native'),executables):
                    path=output/(kind+'-mismatch.bin')
                    subprocess.run([str(exe),str(i//1200),str(i%1200),str(path)],check=True,stdout=subprocess.DEVNULL,cwd=ROOT)
                    dumps.append(path.read_bytes())
                print('First differing RAM/view bytes:',[(hex(n),a,b) for n,(a,b) in enumerate(zip(*dumps)) if a!=b][:30])
                raise SystemExit(f'Parity mismatch at scenario {i // 1200}, frame {i % 1200}: {flat!r} != {native!r}')
        raise SystemExit('Parity trace lengths differ')
    print(f'Flat/MARIA and compact/native parity passed: {len(traces[0])} gameplay and view frames')

if __name__ == '__main__': main()
