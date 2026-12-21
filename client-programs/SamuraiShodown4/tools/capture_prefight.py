from pathlib import Path
import subprocess
s=Path('tools/capture_roster.cpp').read_text();s=s.replace('if(presentation_capture&&!presentation_art){','if(false){')
s=s.replace('        retro_run();','''        if(tick>=1800 && tick<2400)masks[0]=1<<4;
        retro_run();''')
Path('build/capture-prefight.cpp').write_text(s)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-prefight.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-prefight.exe'],check=True)
p=Path('build/reference-timing/prefight');p.mkdir(exist_ok=True)
subprocess.run(['build/capture-prefight.exe','assets/Street Fighter Alpha 2 (USA).sfc',str(p),'2350','1400','0','1','--presentation'],check=True)
