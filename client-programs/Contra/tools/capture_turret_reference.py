"""Execute the original red turret routines in controlled FCEUX RAM fixtures.

The US ROM code is unchanged. RAM is arranged to isolate a red turret, hold a
target and free bullet slots each field; this is not a gameplay/TAS replay.
"""
import json,os,subprocess,time
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle/turret-reference'

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    for old in OUT.glob('tile-*.ppu'):old.unlink()
    boot=[s.split('|')[2] for s in (ROOT/'assets/mars608,aiqiyou-contraj-1p.fm2').read_text().splitlines() if s.startswith('|')][:450]
    (OUT/'boot-inputs.txt').write_text('\n'.join(boot)+'\n')
    script=r'''
local root=ROOT
local names={'right','left','down','up','start','select','B','A'}
local r,w=memory.readbyte,memory.writebyte
local target_x,target_y=64,100
local tile=22
local dumped={}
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
 if r(0x2c)==4 and r(0x90)==1 and r(0x334)>0 and r(0xa0)==0 and r(0xa4)==0 and r(0x31a)>64 then ready=true;break end
end
assert(ready,'Jungle player not ready')
-- Hold the fixture at the gun routine boundary, after player physics.
-- This also suppresses incidental camera movement in an unsupported pose.
local function hold_target()
 w(0x68,0);w(0x8e,1);w(0x90,1)
 w(0x64,0);w(0x65,0);w(0xfd,0);w(0xfc,0xe0)
 w(0xff,math.floor(r(0xff)/2)*2)
 w(0x334,target_x);w(0x31a,target_y)
end
for _,pc in ipairs({0x84ca,0x84d4,0x84e8,0x8537,0x85d1}) do
 memory.registerexec(pc,function()
  if r(0x8000)==0 and r(0x83)==15 and r(0x537)==7 then hold_target();w(0x21,0);w(0x2f,0) end
 end)
end
memory.registerexec(0xebb7,function() if r(0x83)==15 and r(0x537)==7 then tile=r(0x10) end end)
local out=assert(io.open(root..'/trace.json','w'));out:write('[')
local count=0
for kind=0,1 do
 tile=22+kind
 for i=0,15 do
  w(0x4b8+i,0);w(0x30a+i,0)
  for a=0x4c8,0x5e8,16 do w(a+i,0) end
 end
 local s=15
 w(0x4b8+s,1);w(0x528+s,7);w(0x5a8+s,kind)
 w(0x33e+s,192);w(0x324+s,160);w(0x578+s,8)
 w(0x598+s,0x8f)
 for field=1,912 do
  if field==901 then w(0x33e+s,40) end
  local previous_tile=tile
  for i=0,14 do w(0x4b8+i,0);w(0x30a+i,0) end
  w(0x8e,1);w(0x90,1);w(0xae,0);w(0xb0,255)
  local px,py=64,100
  if field>650 then px,py=64,220 elseif field>450 then px,py=224,100 elseif field>250 then px,py=160,0 end
  if field>900 then px,py=64,100 end
  target_x,target_y=px,py
  w(0x334,px);w(0x31a,py);w(0xc4,0);w(0xc6,0)
  w(0x94,0);w(0xa0,0);w(0xa4,0);w(0xb2,0)
  joypad.set(1,{});joypad.set(2,{});emu.frameadvance()
  if count>0 then out:write(',\n') end;count=count+1
  out:write(string.format('{"type":%d,"field":%d,"routine":%d,"x":%d,"y":%d,"frame":%d,"delay":%d,"attack":%d,"aim":%d,"burst":%d,"width":%d,"tile":%d,"px":%d,"py":%d,"bullets":[',kind,field,r(0x4b8+s),r(0x33e+s),r(0x324+s),r(0x568+s),r(0x538+s),r(0x558+s),r(0x5b8+s),r(0x5c8+s),r(0x598+s),tile,r(0x334),r(0x31a)))
  local n=0
  for i=0,14 do
   if r(0x4b8+i)>0 and r(0x528+i)==1 then
    if n>0 then out:write(',') end;n=n+1
    local vx=r(0x508+i)*256+r(0x518+i);if vx>=32768 then vx=vx-65536 end
    local vy=r(0x4e8+i)*256+r(0x4f8+i);if vy>=32768 then vy=vy-65536 end
    out:write(string.format('{"vx":%d,"vy":%d}',vx,vy))
   end
  end
  out:write(']}')
  if field>3 and tile==previous_tile and not dumped[tile] then
   dumped[tile]=true
   local p=assert(io.open(root..'/tile-'..tile..'.ppu','wb'))
   for address=0,0x3fff do p:write(string.char(ppu.readbyte(address))) end
   p:close()
  end
 end
end
out:write(']\n');out:close()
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
            proc.terminate()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill();proc.wait(timeout=5)
    print(OUT/'trace.json')

if __name__=='__main__':main()
