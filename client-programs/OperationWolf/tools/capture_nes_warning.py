"""Audit actual NES APU writes and driver callers; not port gameplay."""
import json,os,subprocess,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/port/nes-warning'
def main():
 OUT.mkdir(parents=True,exist_ok=True)
 script=r'''
local root=ROOT
local out=assert(io.open(root..'/apu.csv','w'));out:write('frame,address,value,pc,sp,caller\n')
local frame=0
local cues=assert(io.open(root..'/cues.csv','w'));cues:write('frame,cue,caller,health\n')
-- Fixed-bank $D2DC tests health and $94; >=24 damage takes $94 & $0f.
-- Log the executed warning caller, separately from its later NMI publication.
local checks=assert(io.open(root..'/warning-checks.csv','w'));checks:write('frame,counter,health\n')
local requests=assert(io.open(root..'/warning-requests.csv','w'));requests:write('frame,counter,health\n')
local function warning_state(f)
 f:write(string.format('%d,%d,%d\n',frame,memory.readbyte(0x94),memory.readbyte(0x31)))
end
memory.registerexec(0xd2dc,function()warning_state(checks)end)
memory.registerexec(0xd2f0,function()warning_state(requests)end)

memory.registerexec(0xda46,function()
 local sp=memory.getregister('s')
 local caller=memory.readbyte(0x100+(sp+1)%256)+256*memory.readbyte(0x100+(sp+2)%256)
 cues:write(string.format('%d,%d,%d,%d\n',frame,memory.getregister('a'),caller,memory.readbyte(0x31)))
end)
memory.registerwrite(0x4000,0x18,function(a,n,v)
 if a<=0x4013 or a==0x4015 or a==0x4017 then
  local sp=memory.getregister('s');local pc=memory.getregister('pc')
  local caller=memory.readbyte(0x100+(sp+1)%256)+256*memory.readbyte(0x100+(sp+2)%256)
  out:write(string.format('%d,%d,%d,%d,%d,%d\n',frame,a,v,pc,sp,caller))
 end
end)
emu.speedmode('nothrottle')
for i=0,2399 do
 frame=i
 local pad={start=(i>=60 and i<64)or(i>=180 and i<184)or(i>=300 and i<304)or(i>400 and i%120<4),B=i>600 and i%30<10,A=i>600 and i%180<4,right=i%240<120,left=i%240>=120}
 if i>=1800 then pad={start=i<1804};memory.writebyte(0x31,26)end
 joypad.set(1,pad);joypad.set(2,{});emu.frameadvance()
 if i==299 or i==899 or i==1799 then
  local f=assert(io.open(root..'/ram-'..i..'.bin','wb'));for a=0,2047 do f:write(string.char(memory.readbyte(a)))end;f:close()
  f=assert(io.open(root..'/cpu-'..i..'.bin','wb'));for a=0x8000,0xffff do f:write(string.char(memory.readbyte(a)))end;f:close()
  gui.savescreenshotas(root..'/screen-'..i..'.png')
 end
end
out:close();cues:close();checks:close();requests:close();local f=assert(io.open(root..'/done','w'));f:write('done');f:close();emu.pause()
'''.replace('ROOT',json.dumps(str(OUT)))
 (OUT/'probe.lua').write_text(script);(OUT/'done').unlink(missing_ok=True)
 shim=Path('/tmp/opwolf-fceux-compat.so');subprocess.run(['cc','-shared','-fPIC','-O2',str(ROOT/'tools/fceux_path_compat.c'),'-o',str(shim)],check=True)
 env=dict(os.environ,QT_QPA_PLATFORM='offscreen',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',FCEUX_HOME=str(OUT),LD_PRELOAD=str(shim))
 with (OUT/'emulator.log').open('w') as log:
  proc=subprocess.Popen(['/usr/games/fceux','--videoDriver','1','--opengl','0','--newppu','0','--no-config','1','--sound','0','--loadlua',str(OUT/'probe.lua'),str(ROOT/'assets/Operation Wolf (USA).nes')],env=env,stdout=log,stderr=log,cwd=ROOT)
  try:
   deadline=time.monotonic()+120
   while not (OUT/'done').exists() and proc.poll() is None and time.monotonic()<deadline:time.sleep(.1)
   if not (OUT/'done').exists():raise RuntimeError((OUT/'emulator.log').read_text()[-2500:])
  finally:
   proc.terminate()
   try:proc.wait(timeout=5)
   except subprocess.TimeoutExpired:proc.kill();proc.wait(timeout=5)
 print(OUT/'apu.csv')
if __name__=='__main__':main()
