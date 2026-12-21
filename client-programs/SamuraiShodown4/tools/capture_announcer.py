"""Capture executed SNES DSP registers, sample RAM and per-channel audio."""
from pathlib import Path
import subprocess
R=Path(__file__).resolve().parents[1]
s=(R/'tools/capture_roster.cpp').read_text().replace('#include "cpuexec.h"','#include "cpuexec.h"\n#include "apu/apu.h"\n#include "apu/bapu/snes/snes.hpp"\nstatic FILE *sound_raw,*sound_log;\nstatic unsigned sound_mask=255;\nstatic bool third_round;')
a=s.index('static void video(');b=s.index('static void poll()',a)
s=s[:a]+'''static void video(const void*,unsigned,unsigned,size_t){}
static void audio(int16_t l,int16_t r){if(sound_raw){fwrite(&l,2,1,sound_raw);fwrite(&r,2,1,sound_raw);}}
static size_t audio_batch(const int16_t *p,size_t n){if(sound_raw)fwrite(p,4,n,sound_raw);return n;}
'''+s[b:]
s=s.replace('    const unsigned attacks[]=', '''    sound_mask=argc>8?atoi(argv[8]):255;third_round=argc>9&&atoi(argv[9]);
    sound_raw=fopen((output_dir+"/audio.s16le").c_str(),"wb");sound_log=fopen((output_dir+"/dsp.csv").c_str(),"w");
    const unsigned attacks[]=''')
s=s.replace('        retro_run();','''        if(third_round&&tick==3720){Memory.RAM[0x73e]=1;Memory.RAM[0x73f]=0;}
        if(third_round&&tick>=3720&&tick<4300)masks[1]=(1<<6)|((tick%40<3)?1<<9:0);
        S9xSetSoundControl(sound_mask);
        retro_run();
        if(tick>=capture_start){
          fprintf(sound_log,"%u,%ld",tick,ftell(sound_raw));
          for(unsigned i=0;i<128;i++)fprintf(sound_log,",%u",SNES::dsp.spc_dsp.read(i));
          fprintf(sound_log,"\\n");
          if(tick%4==0){unsigned char spc[SPC_FILE_SIZE];SNES::smp.save_spc(spc);char name[64];snprintf(name,sizeof(name),"/%06u.spc",tick);write(output_dir+name,spc,sizeof(spc));}
        }''')
s=s.replace('    retro_unload_game();','    fclose(sound_raw);fclose(sound_log);retro_unload_game();')
(R/'build/capture-announcer.cpp').write_text(s)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-announcer.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-announcer.exe'],cwd=R,check=True)
p=R/'build/announcer-isolated';p.mkdir(exist_ok=True)
subprocess.run(['build/capture-announcer.exe','assets/Street Fighter Alpha 2 (USA).sfc',str(p),'3900','1750','0','1','--presentation','128'],cwd=R,check=True)

p=R/'build/announcer-three';p.mkdir(exist_ok=True)
subprocess.run(['build/capture-announcer.exe','assets/Street Fighter Alpha 2 (USA).sfc',str(p),'6000','3700','0','1','--presentation','128','1'],cwd=R,check=True)
