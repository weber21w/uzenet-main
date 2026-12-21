"""Hold the original idle actor on an explicit pose while its tile DMA settles."""
from pathlib import Path
import subprocess
R=Path(__file__).resolve().parents[1]
s=(R/'tools/capture_roster.cpp').read_text()
s=s.replace('            if(presentation_art){','            if(presentation_art){\n                if(tick==2400){initial.resize(retro_serialize_size());retro_serialize(initial.data(),initial.size());}\n                if((tick-2400)%30==0)retro_unserialize(initial.data(),initial.size());',1)
s=s.replace('Memory.RAM[0x71e]=1;', 'Memory.RAM[ramword(0x71a)+2]=presentation_poses[phase];Memory.RAM[0x721]=presentation_poses[phase];Memory.RAM[0x71e]=2;',1)
p=R/'build/capture-final-art.cpp';p.write_text(s)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],str(p),'tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-final-art.exe'],cwd=R,check=True)
