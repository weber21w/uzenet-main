"""Recover large menu portraits by navigating the user's SNES ROM.

Uses the existing capture core without modifying its vendor sources.
Pass --extract-only to reuse build/menu-capture snapshots.
"""
import hashlib,json,subprocess,sys
from pathlib import Path
from graphics import background
R=Path(__file__).resolve().parents[1]
frames={'Ryu':1200,'Ken':1740,'Sagat':2580,'Charlie':2100,'Chun-Li':1470,'M Bison':3480,'Guy':1680,'Gen':3060,'Dan':3540,'Birdie':2220,'Akuma':3300,'Zangief':2010,'Dhalsim':1980}
if '--extract-only' not in sys.argv:
 s=(R/'tools/capture_roster.cpp').read_text()
 s=s.replace('static void capture(const std::string& base){','static void capture(const std::string& base){\n    if(tick<1100 || tick%30)return;')
 s=s.replace('else if(tick<2400){}','else if(true){}')
 s=s.replace('        retro_run();','''        if(tick>=1100){masks[0]=masks[1]=0;}
        if(tick>=1230 && tick<1830 && tick%120<3)masks[0]=1<<7;
        if((tick>=1920 && tick<1923)||(tick>=2040 && tick<2043))masks[0]=1<<5;
        if(tick>=2160 && tick<2523 && tick%120<3)masks[0]=1<<7;
        if((tick>=2640 && tick<2643)||(tick>=2880 && tick<2883)||(tick>=3000 && tick<3003))masks[0]=1<<6;
        if(tick>=2760 && tick<2763)masks[0]=1<<4;
        if((tick>=3120 && tick<3123)||(tick>=3240 && tick<3243))masks[0]=1<<5;
        if((tick>=3360 && tick<3363)||(tick>=3480 && tick<3483))masks[0]=1<<7;
        retro_run();''')
 (R/'build/capture-menu.cpp').write_text(s)
 inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
 subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-menu.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-menu.exe'],cwd=R,check=True)
 (R/'build/menu-capture').mkdir(exist_ok=True)
 subprocess.run([str(R/'build/capture-menu.exe'),'assets/Street Fighter Alpha 2 (USA).sfc','build/menu-capture','3600','1100','0','1'],cwd=R,check=True)
out=R/'assets/select-portraits';out.mkdir(exist_ok=True)
sources={}
for name,frame in frames.items():
 base=R/f'build/menu-capture/{frame:06}'
 if name=='Zangief':base=R/'build/zangief-menu-capture/002010'
 portrait=background(base,0)[1].crop((0,24,72,120))
 portrait.save(out/(name.lower().replace(' ','-')+'.png'))
 sources[name]=dict(frame=frame,source=str(base.relative_to(R)),layer=0,crop=[0,24,72,120],sha256={ext:hashlib.sha256(base.with_suffix('.'+ext).read_bytes()).hexdigest() for ext in ('vram','cgram','json')})
(out/'sources.json').write_text(json.dumps(sources,indent=2)+'\n')
