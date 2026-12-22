"""Compare canonical state and views across packed/unpacked C gameplay."""
from pathlib import Path
import subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
sources=[str(p) for p in sorted((ROOT/'src').glob('*.c')) if p.name!='main.c']+[str(ROOT/'tests/port_parity.c')]
traces=[]
for packed in (0,1):
 exe=b/f'packed_state{packed}_check'
 subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(ROOT/'include'),'-DJOUST_NATIVE_VIDEO=1',f'-DJOUST_PACKED_BIRD_FLAGS={packed}',*sources,'-o',str(exe)],check=True)
 result=subprocess.run([str(exe)],capture_output=True);assert result.returncode==0,(packed,result.returncode,result.stderr.decode())
 traces.append(result.stdout.splitlines())
assert len(traces[0])==19200
for i,(a,c) in enumerate(zip(*traces)):
 if a!=c:
  for packed in (0,1):subprocess.run([str(b/f'packed_state{packed}_check'),str(i//1200),str(i%1200),str(b/f'packed_state{packed}_mismatch.bin')],stdout=subprocess.DEVNULL,check=True)
  raise AssertionError(dict(scenario=i//1200,frame=i%1200,before=a,after=c))
(b/'packed-state75-parity.json').write_text('{"frames":19200,"scenarios":16,"canonical_ram_and_views_match":true}\n')
print('Packed/unpacked canonical gameplay and view parity: 19200 frames pass')
