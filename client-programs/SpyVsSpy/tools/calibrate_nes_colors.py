#!/usr/bin/env python3
"""Measure all 64 FCEUX default NES RGB codes, separately from game artwork."""
import json
import os
from pathlib import Path
import select
import shutil
import subprocess
import time
from hashlib import sha256
from PIL import Image
from rom import ROOT,source_rom,Rom,write_if_changed
from title_assets import TITLE_REFERENCE_RGB

out=ROOT/'data/reference-color';out.mkdir(parents=True,exist_ok=True)
rom=Rom.read(source_rom());fceux=Path('/usr/games/fceux')
xvfb=Path(shutil.which('Xvfb') or ROOT/'data/reference/host-tools/unpacked/usr/bin/Xvfb')
script='''local root=ROOT
emu.speedmode('maximum')
for i=1,300 do emu.frameadvance() end
for c=0,63 do
 for a=0x100,0x11f do memory.writebyte(a,c) end
 for a=0x55a,0x579 do memory.writebyte(a,c) end
 memory.writebyte(1,0x18)
 memory.writebyte(7,6)
 for i=1,3 do emu.frameadvance() end
 local f=assert(io.open(root..string.format('color-%02X.ppu',c),'wb'))
 for a=0x3f00,0x3f1f do f:write(string.char(ppu.readbyte(a))) end
 f:close()
 gui.savescreenshotas(root..string.format('color-%02X.png',c))
 emu.frameadvance()
end
local f=assert(io.open(root..'done','w'));f:write('done');f:close()
emu.pause()
'''.replace('ROOT',json.dumps(str(out)+'/'))
write_if_changed(out/'calibrate.lua',script);(out/'done').unlink(missing_ok=True)
subprocess.run(['cc','-shared','-fPIC',str(ROOT/'tools/fceux_realpath.c'),'-o',str(out/'realpath.so')],check=True)
shutil.copyfile(source_rom(),out/'source.nes')
with (out/'xvfb.log').open('w') as xl,(out/'fceux.log').open('w') as fl:
 display=subprocess.Popen([str(xvfb),'-displayfd','1','-screen','0','800x600x24','-nolisten','tcp'],stdout=subprocess.PIPE,stderr=xl)
 proc=None
 try:
  assert select.select([display.stdout],[],[],5)[0]
  number=display.stdout.readline().decode().strip();assert number.isdecimal()
  env=dict(os.environ,DISPLAY=':'+number,QT_QPA_PLATFORM='xcb',SDL_VIDEODRIVER='x11',LD_PRELOAD=str(out/'realpath.so'))
  proc=subprocess.Popen([str(fceux),'--no-config','1','--sound','0','--pal','0','--loadlua',str(out/'calibrate.lua'),str(out/'source.nes')],cwd=out,env=env,stdout=fl,stderr=fl)
  deadline=time.monotonic()+45
  while not (out/'done').exists():
   assert proc.poll() is None,'FCEUX exited'
   assert time.monotonic()<deadline,'Calibration timeout'
   time.sleep(.05)
 finally:
  if proc and proc.poll() is None:proc.kill();proc.wait()
  display.terminate();display.wait()
rgb=[];images={}
for c in range(64):
 path=out/('color-%02X.png'%c)
 im=Image.open(path).convert('RGB')
 assert (out/('color-%02X.ppu'%c)).read_bytes()==bytes([c])*32,('Palette upload',c)
 colors=im.getcolors(im.width*im.height)
 assert len(colors)==1,('Flat calibration image',c,colors[:5])
 rgb.append(colors[0][1]);images[path.name]=sha256(path.read_bytes()).hexdigest()
assert all(rgb[c]==v for c,v in TITLE_REFERENCE_RGB.items()),('Existing color mismatch',rgb)
report={'rom_sha256':rom.digest,'fceux_sha256':sha256(fceux.read_bytes()).hexdigest(),'lua_sha256':sha256(script.encode()).hexdigest(),
        'images':images,'image_size':im.size,'rgb':rgb,
        'scope':'Source RAM palette uploads to all 64 codes; conversion calibration only, not game artwork.'}
write_if_changed(out/'report.json',json.dumps(report,indent=2)+'\n')
print('PASS: all 64 NES RGB codes measured; existing seven title codes match')
