"""Capture normals, reactions, stages, presentation and normal throws."""
import subprocess
from pathlib import Path
from final_roster import ROSTER
from compact_final_captures import compact
R=Path(__file__).resolve().parents[1]
source=(R/'tools/capture_roster.cpp').read_text()
# Normal extraction consumes tick/actor/box records, not per-frame screenshots.
source=source.replace('static void capture(const std::string& base){','static void capture(const std::string& base){\n    if(sagat_capture)return;')
source=source.replace('    const unsigned attacks[]=', '    impact_capture=false;collision_check=false;\n    const unsigned attacks[]=')
source=source.replace('"/special-steps.bin"','"/special-freeze.csv"').replace('fwrite(&tick,4,1,special_steps);fwrite(Memory.RAM,1,0x2000,special_steps);','fprintf(special_steps,"%u,%u\\n",tick,Memory.RAM[0x1d7f]);')
(R/'build/capture-final-roster.cpp').write_text(source)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-final-roster.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-final-roster.exe'],cwd=R,check=True)
for name,identity in ROSTER:
 jobs=[('capture-final-roster',name+'-normals',13200,2400,identity,0,'--sagat','0'),
       ('capture-final-roster','reactions-'+name,2650,2400,0,identity,'--reactions','0'),
       ('capture-final-roster','celebrate-'+str(identity),4000,0,identity,0,'--presentation'),
       ('capture-final-roster','stage-'+name,2401,2400,0,identity,'--presentation'),
       ('capture-final-roster','vs-'+name,1760,1400,identity,0,'--presentation'),
       ('capture-throw','throw-'+name,2800,2300,identity,0,'--presentation')]
 for exe,folder,count,start,a,b,*mode in jobs:
  out=R/'build/reference-timing'/folder;out.mkdir(exist_ok=True)
  marker=out/'capture-complete.txt'
  if marker.exists():continue
  print('CAPTURE',folder,flush=True)
  with (out/'capture.log').open('w') as log:
   subprocess.run([str(R/f'build/{exe}.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(count),str(start),str(a),str(b),*mode],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
  marker.write_text('complete\n')
  compact(out)
