"""Build a private CUzeBox UART/stack fixture without changing the shared emulator."""
import argparse,shutil,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--source',type=Path,default=R.parents[2]/'tools/CUzeboxEX')
p.add_argument('--fast-api',action='store_true',help='Reduce host sleep while paused; AVR cycle timing is unchanged')
a=p.parse_args()
D=R/'build/jungle'/('emulator-net-fast' if a.fast_api else 'emulator-net');D.mkdir(parents=True,exist_ok=True)
for f in a.source.iterdir():
    if f.is_file() and (f.suffix in ('.c','.h','.inc','.mk','.txt') or f.name in ('Makefile','LICENSE')):shutil.copy2(f,D/f.name)
for name in ('microui','third_party','tools','web'):
    if (a.source/name).is_dir():shutil.copytree(a.source/name,D/name,dirs_exist_ok=True)
subprocess.run(['patch','-p1','-i',str(R/'tools/emulator-probe.patch')],cwd=D,check=True)
if a.fast_api:
    path=D/'main.c';source=path.read_text()
    old='if (main_headless && main_ispause){ SDL_Delay(5U); }'
    assert source.count(old)==1
    path.write_text(source.replace(old,'if (main_headless && main_ispause){ SDL_Delay(1U); }'))
with (D.parent/'emulator-net-build.log').open('w') as log:
    subprocess.run(['make','-j4'],cwd=D,stdout=log,stderr=subprocess.STDOUT,check=True)
print(D/'cuzebox')
