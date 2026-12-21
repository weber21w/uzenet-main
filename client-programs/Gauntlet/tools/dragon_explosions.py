"""Extract the dragon's original 19 explosions using bank 12's 6502 routine."""
from pathlib import Path
import sys,json
ROOT=Path(__file__).resolve().parents[1]
def build():
 sys.path.insert(0,str(ROOT/'build/python'))
 from py65.devices.mpu6502 import MPU
 rom=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()
 memory=list((ROOT/'build/levels/099.cpu').read_bytes())
 memory[0x8000:0xa000]=rom[16+12*8192:16+13*8192]
 memory[0x25:0x2f]=memory[0xc00b:0xc015]
 memory[0x26:0x28]=[0xe8,0x82]
 memory[0x13]=0;memory[0x15:0x1d]=[0]*8;memory[0x2f:0x37]=[128]*8
 memory[0x70]=memory[0x71]=0;memory[0xc248]=0x60
 events=[];timeline=[]
 for frame in range(256):
  before=memory[0x26]+memory[0x27]*256
  cpu=MPU(memory=memory);cpu.pc=0x8224;cpu.sp=253;memory[0x1fe:0x200]=[254,127]
  for _ in range(10000):
   if cpu.pc==0x7fff:break
   cpu.step()
  else:raise AssertionError('Explosion routine did not return')
  after=memory[0x26]+memory[0x27]*256
  if after!=before:events.append((frame,memory[before],memory[before+1]))
  timeline.append([(memory[0x43+i],memory[0x4d+i],memory[0x2f+i]) for i in range(8) if memory[0x2f+i]<128])
  if after==0x8321:break
 assert len(events)==19 and len(timeline)<256
 ppu=(ROOT/'build/levels/099.ppu').read_bytes();tiles=memory[0x82e1:0x82e8]
 frames=[];refs=[]
 for tile in tiles:
  image=[]
  for y in range(16):
   for x in range(16):
    t=tile+(y//8)*2+x//8;b=7-x%8;yy=y%8
    image.append(((ppu[t*16+yy]>>b)&1)|(((ppu[t*16+yy+8]>>b)&1)<<1))
  data=bytes(sum(image[i+j]<<(6-j*2) for j in range(4)) for i in range(0,256,4))
  if data not in frames:frames.append(data)
  refs.append(frames.index(data))
 assert len(frames)<=5
 data=b''.join(frames).ljust(320,b'\0')+bytes(v for event in events for v in event)
 births=bytearray(16)
 for when,_,_ in events:births[when>>3]|=1<<(when&7)
 data+=births
 report=dict(events=events,fields=len(timeline),peak=max(map(len,timeline)),tile_refs=refs,timeline=timeline)
 folder=ROOT/'build/presentation2';folder.mkdir(exist_ok=True)
 (folder/'explosion-oracle.json').write_text(json.dumps(report,indent=2)+'\n')
 (ROOT/'dragon_presentation.h').write_text('/* Generated from original bank 12. */\n#define DRAGON_EXPLOSION_FIELDS '+str(len(timeline))+'\n')
 return bytes(refs),data,ppu[0x3f19:0x3f1c]
if __name__=='__main__':
 refs,data,palette=build();print(len(data),list(refs),list(palette))
