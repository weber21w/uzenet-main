"""Exact compressed join and bank-boundary regression, without emulator copies."""
from pathlib import Path
import subprocess,json
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build/join-compression';out.mkdir(exist_ok=True)
exe=out/'codec.exe'
subprocess.run(['C:/mingw32/bin/gcc.exe','-std=c99','-O2','-Wall','-Wextra','-I'+str(ROOT/'network'),str(ROOT/'tests/join_codec.c'),str(ROOT/'network/snapshot.c'),'-o',str(exe)],check=True)
results=[subprocess.check_output([str(exe)],text=True)]
for base in (ROOT/'build/uzenet/snapshot').glob('*-base.bin'):
 for stage in ('arrival','active'):
  state=base.with_name(base.name.replace('base',stage))
  if state.exists():results.append(subprocess.check_output([str(exe),str(base),str(state)],text=True))
print(''.join(results))
(out/'codec.json').write_text(json.dumps(dict(passed=True,output=results),indent=2)+'\n')
