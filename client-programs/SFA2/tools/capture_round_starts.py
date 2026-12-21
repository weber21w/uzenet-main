from pathlib import Path
import subprocess
s=Path('tools/capture_roster.cpp').read_text().replace('if(presentation_capture&&!presentation_art){','if(false){')
s=s.replace('        retro_run();','''        if(tick>=3600 && tick<3900)masks[0]=1<<4;
        if(tick==3900){Memory.RAM[0x7be]=1;Memory.RAM[0x7bf]=0;unsigned x=ramword(0x709)+32;Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;}
        if(tick>=3920 && tick<4300 && tick%40<2)masks[1]=1<<9;
        retro_run();''')
Path('build/capture-rounds.cpp').write_text(s)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-rounds.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-rounds.exe'],check=True)
p=Path('build/reference-timing/round-starts');p.mkdir(exist_ok=True)
subprocess.run(['build/capture-rounds.exe','assets/Street Fighter Alpha 2 (USA).sfc',str(p),'6000','3300','12','0','--presentation'],check=True)
