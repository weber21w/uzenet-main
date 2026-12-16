"""Capture decoded CHR, palettes and APU writes from the user's US ROM.

The Japanese movie's input rows are used as a convenient controller sequence;
this is not a synchronized movie reference. No game memory is changed.
"""
import json
import os
from pathlib import Path
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build' / 'jungle' / 'reference'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    movie = ROOT / 'assets/mars608,aiqiyou-contraj-1p.fm2'
    inputs = [s.split('|')[2] for s in movie.read_text().splitlines() if s.startswith('|')]
    (OUT / 'inputs.txt').write_text('\n'.join(inputs) + '\n')
    script = r'''
local root=ROOT
local trace=assert(io.open(root..'/apu.csv','w'))
trace:write('frame,address,value\n')
local frame=0
memory.registerwrite(0x4000,0x18,function(a,n,v)
 if a<=0x4013 or a==0x4015 or a==0x4017 then
  trace:write(string.format('%d,%d,%d\n',frame,a,v))
 end
end)
local inputs=assert(io.open(root..'/inputs.txt','r'))
local names={'right','left','down','up','start','select','B','A'}
emu.speedmode('nothrottle')
for i=0,1799 do
 frame=i; local row=inputs:read('*l');local pad={}
 for j=1,8 do pad[names[j]]=row:sub(j,j)~='.' end
 joypad.set(1,pad);joypad.set(2,{});emu.frameadvance()
 if i==899 then
  local f=assert(io.open(root..'/jungle.ppu','wb'))
  for a=0,16383 do f:write(string.char(ppu.readbyte(a))) end;f:close()
  f=assert(io.open(root..'/jungle.ram','wb'))
  for a=0,2047 do f:write(string.char(memory.readbyte(a))) end;f:close()
  gui.savescreenshotas(root..'/jungle.png')
 end
end
trace:close();inputs:close()
local f=assert(io.open(root..'/done','w'));f:write('complete');f:close();emu.pause()
'''.replace('ROOT', json.dumps(str(OUT)))
    (OUT / 'capture.lua').write_text(script)
    shim = OUT / 'fceux-path-compat.so'
    subprocess.run(['cc', '-shared', '-fPIC', '-O2', str(ROOT/'tools/fceux_path_compat.c'), '-o', str(shim)], check=True)
    home = OUT / 'fceux-home'
    home.mkdir(exist_ok=True)
    done = OUT/'done'
    done.unlink(missing_ok=True)
    env = dict(os.environ, QT_QPA_PLATFORM='offscreen', SDL_VIDEODRIVER='dummy',
               SDL_RENDER_DRIVER='software', SDL_AUDIODRIVER='dummy',
               FCEUX_HOME=str(home), LD_PRELOAD=str(shim))
    with (OUT/'emulator.log').open('w') as log:
        proc = subprocess.Popen(['/usr/games/fceux', '--videoDriver', '1', '--opengl', '0',
                                 '--newppu', '0', '--no-config', '1', '--sound', '0',
                                 '--loadlua', str(OUT/'capture.lua'), str(ROOT/'assets/Contra (USA).nes')],
                                cwd=ROOT, env=env, stdout=log, stderr=log)
        try:
            deadline = time.monotonic()+120
            while not done.exists() and proc.poll() is None and time.monotonic()<deadline:
                time.sleep(.1)
            if not done.exists():
                raise RuntimeError((OUT/'emulator.log').read_text()[-3000:])
        finally:
            proc.terminate()
            proc.wait(timeout=5)
    print(OUT)


if __name__ == '__main__':
    main()
