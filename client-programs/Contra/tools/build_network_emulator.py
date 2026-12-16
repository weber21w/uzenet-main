"""Build a private CUzeBox UART/stack fixture without changing the shared emulator."""
import argparse,shutil,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--source',type=Path,default=R.parents[1]/'tools/CUzeboxEX');a=p.parse_args()
D=R/'build/jungle/emulator-net';D.mkdir(parents=True,exist_ok=True)
for f in a.source.iterdir():
    if f.is_file() and (f.suffix in ('.c','.h','.inc','.mk','.txt') or f.name in ('Makefile','LICENSE')):shutil.copy2(f,D/f.name)
for name in ('microui','third_party','tools','web'):
    if (a.source/name).is_dir():shutil.copytree(a.source/name,D/name,dirs_exist_ok=True)
subprocess.run(['patch','-p1','-i',str(R/'tools/emulator-probe.patch')],cwd=D,check=True)
with (D.parent/'emulator-net-build.log').open('w') as log:
    subprocess.run(['make','-j4'],cwd=D,stdout=log,stderr=subprocess.STDOUT,check=True)
print(D/'cuzebox')
