"""Recover 15 Hz boot imagery without changing the storyboard captures."""
from pathlib import Path
import subprocess
R=Path(__file__).resolve().parents[1];O=R/'build/reference-timing/fmv-source';O.mkdir(exist_ok=True)
s=(R/'build/capture-intro.cpp').read_text().replace('if(tick%12)return;','if(tick%4)return;')
for line in ('write(base+".vram",visible_vram,65536);','write(base+".cgram",PPU.CGDATA,512);','write(base+".oam",PPU.OAMData,544);','write(base+".wram",visible_wram,reference_capture?sizeof(visible_wram):8192);'):
 s=s.replace(line,'')
(R/'build/capture-fmv.cpp').write_text(s)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-fmv.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-fmv.exe'],cwd=R,check=True)
with (O/'capture.log').open('w') as log:
 subprocess.run(['build/capture-fmv.exe','assets/Street Fighter Alpha 2 (USA).sfc',str(O),'3844','864'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
