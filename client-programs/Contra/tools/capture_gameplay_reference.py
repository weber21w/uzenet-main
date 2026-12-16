"""Record unmodified US NES player state for matching 60 Hz input sequences.

The supplied Japan TAS is used only to get through the menus. After frame 449,
all input is our explicit US-ROM test. No RAM or game code is modified.
"""
import json,os,subprocess,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle/gameplay-reference'

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    rows=[s.split('|')[2] for s in (ROOT/'assets/mars608,aiqiyou-contraj-1p.fm2').read_text().splitlines() if s.startswith('|')]
    (OUT/'boot-inputs.txt').write_text('\n'.join(rows[:450])+'\n')
    pads=[0]*65+[1]*40+[0]*3+[128]+[0]*59+[129]+[1]*59+[2]*40+[0]*20
    (OUT/'pads.txt').write_text('\n'.join(map(str,pads))+'\n')
    script=r'''
local root=ROOT
local names={'right','left','down','up','start','select','B','A'}
emu.speedmode('nothrottle')
local f=assert(io.open(root..'/boot-inputs.txt','r'))
for line in f:lines() do
 local pad={};for j=1,8 do pad[names[j]]=line:sub(j,j)~='.' end
 joypad.set(1,pad);joypad.set(2,{});emu.frameadvance()
end
f:close()
local ready=false
for i=1,900 do
 joypad.set(1,{});joypad.set(2,{});emu.frameadvance()
 if memory.readbyte(0x2c)==4 and memory.readbyte(0x90)==1 and memory.readbyte(0x334)>0 and memory.readbyte(0xa0)==0 and memory.readbyte(0xa4)==0 and memory.readbyte(0x31a)>64 then ready=true;break end
end
assert(ready,'US ROM did not reach a grounded Jungle player')
local out=assert(io.open(root..'/trace.csv','w'))
out:write('pad,x,y,vy,fraction,jump,edge,freeze,aim,water,state,scroll,screen,routine,levelroutine\n')
local function record(pad)
 local r=memory.readbyte
 local vy=r(0xc6)*256+r(0xc4);if vy>=32768 then vy=vy-65536 end
 out:write(string.format('%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n',pad,r(0x334),r(0x31a),vy,r(0x94),r(0xa0),r(0xa4),r(0xb8),r(0xc2),r(0xb2),r(0x90),r(0xfd),r(0x64),r(0x18),r(0x2c)))
end
record(-1)
f=assert(io.open(root..'/pads.txt','r'))
for line in f:lines() do
 local n=tonumber(line);local pad={}
 for j=1,8 do pad[names[j]]=math.floor(n/2^(j-1))%2==1 end
 joypad.set(1,pad);joypad.set(2,{});emu.frameadvance();record(n)
end
f:close();out:close()
f=assert(io.open(root..'/collision.bin','wb'))
for a=0x680,0x6ff do f:write(string.char(memory.readbyte(a))) end
f:close()
f=assert(io.open(root..'/done','w'));f:write('done');f:close();emu.pause()
'''.replace('ROOT',json.dumps(str(OUT)))
    (OUT/'capture.lua').write_text(script)
    shim=ROOT/'build/jungle/reference/fceux-path-compat.so'
    if not shim.exists():subprocess.run(['cc','-shared','-fPIC','-O2',str(ROOT/'tools/fceux_path_compat.c'),'-o',str(shim)],check=True)
    done=OUT/'done';done.unlink(missing_ok=True)
    env=dict(os.environ,QT_QPA_PLATFORM='offscreen',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',FCEUX_HOME=str(OUT),LD_PRELOAD=str(shim))
    with (OUT/'emulator.log').open('w') as log:
        proc=subprocess.Popen(['/usr/games/fceux','--videoDriver','1','--opengl','0','--newppu','0','--no-config','1','--sound','0','--loadlua',str(OUT/'capture.lua'),str(ROOT/'assets/Contra (USA).nes')],env=env,cwd=ROOT,stdout=log,stderr=log)
        try:
            deadline=time.monotonic()+90
            while not done.exists() and proc.poll() is None and time.monotonic()<deadline:time.sleep(.1)
            if not done.exists():raise RuntimeError((OUT/'emulator.log').read_text()[-3000:])
        finally:
            proc.terminate();proc.wait(timeout=5)
    print(OUT/'trace.csv')
if __name__=='__main__':main()
