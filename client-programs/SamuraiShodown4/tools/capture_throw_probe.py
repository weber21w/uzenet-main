"""Record an actual close medium-punch throw, including both actor states."""
from pathlib import Path
import subprocess,sys
R=Path(__file__).resolve().parents[1]
s=(R/'tools/capture_roster.cpp').read_text()
s=s.replace('static bool super_capture', 'static FILE *interaction_steps;\nstatic bool super_capture',1)
s=s.replace('    unsigned pc=Registers.PBPC;', '''    unsigned pc=Registers.PBPC;
    if(pc==0xc1c02f&&Registers.X.W==0x700){
        if(!interaction_steps)interaction_steps=fopen((output_dir+"/interaction-steps.bin").c_str(),"wb");
        fwrite(&tick,4,1,interaction_steps);fwrite(Memory.RAM,1,8192,interaction_steps);
    }''',1)
s=s.replace('if(tick==2400){Memory.RAM[0x9be]=1;Memory.RAM[0x9bf]=0;unsigned x=ramword(0x709)+32;',
            'if(tick==2400){unsigned x=ramword(0x709)+16;')
s=s.replace('if(tick>=2420&&tick<2600&&(tick%40)<2)masks[0]=1<<9;',
            'Memory.RAM[0xf4]=0;if(tick>=2420&&tick<2424)masks[0]=(1<<7)|(1<<(p1==3?10:9));')
if '--tech' in sys.argv:
    s=s.replace('        retro_run();','        if(tick>=2422&&tick<2425)masks[1]=(1<<6)|(1<<9);\n        retro_run();')
(R/'build/capture-throw.cpp').write_text(s)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-throw.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-throw.exe'],cwd=R,check=True)
for name,c in [('ryu',0),('ken',1),('sagat',11),('charlie',3),('chun-li',4),('gen',17),('guy',7),('dan',12),('m-bison',10),('birdie',8),('akuma',2),('zangief',16),('dhalsim',15)]:
    target=sys.argv[sys.argv.index('--fighter')+1] if '--fighter' in sys.argv else None
    if target and name!=target:continue
    if '--tech' in sys.argv and not target and name!='ryu':continue
    folder=R/'build/reference-timing'/('throw-'+name+('-tech' if '--tech' in sys.argv else ''));folder.mkdir(exist_ok=True)
    print('Throw capture',name,flush=True)
    subprocess.run([str(R/'build/capture-throw.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(folder),'2800','2300',str(c),'0','--presentation'],cwd=R,check=True)
