"""Execute the supplied NES sound driver in isolation and capture complete cues.

The test cartridge contains only the ROM's fixed sound bank and a tiny caller.
These traces are audio assets, never substituted for native game simulation.
"""
import hashlib,json,os,struct,subprocess,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio/nes-cues'
def main():
 OUT.mkdir(parents=True,exist_ok=True)
 source=(ROOT/'assets/Operation Wolf (USA).nes').read_bytes()
 prg=bytearray(b'\xea'*16384+source[16+7*16384:16+8*16384])
 prg[:3]=bytes.fromhex('4c0080')
 init=bytes.fromhex('78d8a2ff9aa9008d00208d01202000da4c0080')
 play=bytes.fromhex('ad0006f0082006daa9008d00062003da4c0080')
 prg[0x100:0x100+len(init)]=init;prg[0x120:0x120+len(play)]=play
 struct.pack_into('<HHH',prg,32762,0x8000,0x8100,0x8000)
 rom=OUT/'driver.nes';rom.write_bytes(b'NES\x1a\x02\x00'+bytes(10)+prg)
 script=r'''
local root=ROOT
local regs={};for i=0,23 do regs[i]=0 end
local reset=0;local writes=0;local dmc=0
memory.registerwrite(0x4000,24,function(a,n,v)
 regs[a-0x4000]=v;writes=writes+1
 if a==0x4003 then reset=bit.bor(reset,1)end
 if a==0x4007 then reset=bit.bor(reset,2)end
 if a==0x400b then reset=bit.bor(reset,4)end
 if(a==0x4010 or a==0x4012 or a==0x4013)and v~=0 then dmc=dmc+1 end
end)
emu.speedmode('nothrottle');emu.frameadvance()
local report=assert(io.open(root..'/cues.csv','w'));report:write('cue,frames,loop_start,writes,dmc\n')
for cue=1,38 do
 memory.setregister('pc',0x8100);emu.frameadvance()
 for i=0,23 do regs[i]=0 end
 memory.writebyte(0x600,cue);writes=0;dmc=0
 local out=assert(io.open(root..'/cue-'..cue..'.bin','wb'));local seen={};local loop=-1;local frames=0
 for frame=0,11999 do
  reset=0;memory.setregister('pc',0x8120);emu.frameadvance()
  local active=0;local state=string.char(memory.readbyte(0x700)%2)
  for ch=0,7 do
   local base=0x701+ch*28;local live=memory.readbyte(base+2)~=0
   if live then active=bit.bor(active,2^ch)end
   for i=0,27 do
    local v=live and memory.readbyte(base+i)or 0
    if i==25 then v=v%16 end
    state=state..string.char(v)
   end
  end
  local bytes='';for i=0,23 do bytes=bytes..string.char(regs[i])end
  out:write(bytes..string.char(active,reset));frames=frame+1
  -- Include the register latch and oscillator-reset requests in loop identity.
  state=state..bytes
  if active==0 then break end
  if seen[state]then loop=seen[state];break end
  seen[state]=frame
 end
 out:close();report:write(string.format('%d,%d,%d,%d,%d\n',cue,frames,loop,writes,dmc));report:flush()
end
report:close();local f=assert(io.open(root..'/done','w'));f:write('done');f:close();emu.pause()
'''.replace('ROOT',json.dumps(str(OUT)))
 (OUT/'capture.lua').write_text(script);(OUT/'done').unlink(missing_ok=True)
 shim=Path('/tmp/opwolf-fceux-compat.so')
 subprocess.run(['cc','-shared','-fPIC','-O2',str(ROOT/'tools/fceux_path_compat.c'),'-o',str(shim)],check=True)
 env=dict(os.environ,QT_QPA_PLATFORM='offscreen',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',FCEUX_HOME=str(OUT),LD_PRELOAD=str(shim))
 with(OUT/'emulator.log').open('w')as log:
  proc=subprocess.Popen(['/usr/games/fceux','--videoDriver','1','--opengl','0','--newppu','0','--no-config','1','--sound','0','--loadlua',str(OUT/'capture.lua'),str(rom)],env=env,stdout=log,stderr=log,cwd=ROOT)
  try:
   deadline=time.monotonic()+600
   while not(OUT/'done').exists()and proc.poll()is None and time.monotonic()<deadline:time.sleep(.2)
   if not(OUT/'done').exists():raise RuntimeError((OUT/'emulator.log').read_text()[-2500:])
  finally:proc.terminate();proc.wait(timeout=5)
 (OUT/'source.json').write_text(json.dumps({'rom_sha256':hashlib.sha256(source).hexdigest(),'driver_entrypoints':{'init':0xda00,'tick':0xda03,'request':0xda06},'format':'26 bytes/frame: APU 4000..4017, active channels, phase resets'},indent=2)+'\n')
 print((OUT/'cues.csv').read_text())
if __name__=='__main__':main()
