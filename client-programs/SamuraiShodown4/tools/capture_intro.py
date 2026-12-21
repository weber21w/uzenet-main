"""Unattended original boot/attract capture with frame-aligned mixed audio."""
from pathlib import Path
import subprocess
R=Path(__file__).resolve().parents[1];O=R/'build/reference-timing/intro-source';O.mkdir(exist_ok=True)
s=(R/'tools/capture_roster.cpp').read_text()
s=s.replace('static unsigned tick,', 'static FILE *intro_audio;\nstatic unsigned tick,')
s=s.replace('static void audio(int16_t,int16_t){}','static void audio(int16_t l,int16_t r){fwrite(&l,2,1,intro_audio);fwrite(&r,2,1,intro_audio);}')
s=s.replace('static size_t audio_batch(const int16_t*,size_t n){return n;}','static size_t audio_batch(const int16_t *p,size_t n){fwrite(p,4,n,intro_audio);return n;}')
s=s.replace('static void capture(const std::string& base){','static void capture(const std::string& base){\n    if(tick%12)return;')
start=s.index('    for(tick=0;tick<total;tick++){');end=s.index('        retro_run();',start)
s=s[:start]+'''    intro_audio=fopen((output_dir+"/audio.s16le").c_str(),"wb");
    for(tick=0;tick<total;tick++){
        masks[0]=masks[1]=0;
'''+s[end:]
s=s.replace('    retro_unload_game();','    fclose(intro_audio);retro_unload_game();')
(R/'build/capture-intro.cpp').write_text(s)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-intro.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-intro.exe'],cwd=R,check=True)
with (O/'capture.log').open('w') as log:
 subprocess.run(['build/capture-intro.exe','assets/Street Fighter Alpha 2 (USA).sfc',str(O),'4500','0'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
