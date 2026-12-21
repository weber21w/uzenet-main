"""Additional controller-driven Dhalsim probes; retain compact source evidence."""
import json,subprocess,sys
from pathlib import Path
from capture_next_specials import build,R
if '--reuse' not in sys.argv:
 build(True)
 s=(R/'build/capture-next-specials.cpp').read_text()
 s=s.replace('pc>=0xc10000&&pc<0xc80000&&(ramword(0x28)==0x700||Registers.X.W==0x700)', 'pc>=0xc00000&&pc<0xc80000')
 (R/'build/capture-dhalsim-behavior.cpp').write_text(s)
 inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
 subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-dhalsim-behavior.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-dhalsim-behavior.exe'],cwd=R,check=True)
plan=json.loads((R/'build/reference-timing/dhalsim-specials-whiff/plan.json').read_text())
for label,gap in [('near',60),('far',180)]:
 d=R/f'build/reference-timing/dhalsim-behavior-{label}';d.mkdir(exist_ok=True)
 (d/'plan.json').write_text(json.dumps(plan,indent=2))
 inputs=[p['inputs'].get(str(t),0) for p in plan for t in range(720)]
 (d/'inputs.txt').write_text(' '.join(map(str,inputs)))
 subprocess.run([str(R/'build/capture-dhalsim-behavior.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(d),str(2400+len(inputs)),'2400','15','0','--sagat','14',str(d/'inputs.txt'),str(gap)],cwd=R,check=True)
