"""Check real AVR sorcerer visibility state AND the rendered world tile map."""
import json,struct
from emulator_calls import Calls,ROOT
from probe_close_shots import ROM,oracle
OUT=ROOT/'build/fire-overlap'

def main():
 rows=[]
 with Calls(ROOT/'default',OUT/'sorcerer') as c:
  c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
  c.put('s240_enabled',0);c.put('s240_busy',1);c.put('cached_x',255);c.put('cached_y',255)
  c.write('SPIRAM',0,bytes(131072))
  c.write('SPIRAM',107384,bytes([41,42,43,44,0])*8)
  for slot,phase,hp in ((20,64,3),(20,0,3),(20,64,131),(28,0,3)):
   mem=ROM.copy();mem[:2048]=bytes(2048)
   mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128
   mem[0x75]=mem[0x73]=slot;mem[0x400+slot]=22
   mem[0x480+slot]=mem[0x500+slot]=80;mem[0x580+slot]=hp
   mem[0x10a]=slot;mem[0x480]=mem[0x500]=112
   mem[0xa6]=2;mem[0xa7]=128;mem[5]=phase
   c.write('SPIRAM',97088,bytes(mem[:2048]));c.call('NesCache',[(24,1,1)])
   for address,size in ((4128,3840),(7968,3840),(92224,3840)):
    c.write('SPIRAM',address,bytes(size))
   c.write('SPIRAM',15808+slot,b'\x16')
   c.write('SPIRAM',96064+slot*8,struct.pack('<6BH',20,20,22,0,hp,int(hp<128),0))
   for name,value,size in (('player_count',1,1),('player_enabled',1,1),('player_health',500,2),('player_px',224,2),('player_py',224,2),('player_class',2,1),('game_frame',phase,2)):
    c.put(name,value,size)
   if hp<128:c.call('LevelMonster',[(24,20,1),(22,20,1),(20,22,1),(18,0,1)])
   oracle(mem,0x8fc0)
   c.call('NativeActor',[(24,0,1),(22,slot,1)])
   actor=list(c.api.memory('SPIRAM',96064+slot*8,8))
   assert [actor[0],actor[1],actor[4]]==[mem[0x480+slot]//4,mem[0x500+slot]//4,mem[0x580+slot]]
   tilemap=c.api.memory('SPIRAM',4128,3840)
   drawn=[(i,v) for i,v in enumerate(tilemap) if v]
   invisible=bool(actor[4]&128)
   assert bool(drawn)!=invisible,(actor,drawn)
   if drawn:assert len(drawn)==4 and {v for _,v in drawn}=={41,42,43,44}
   rows.append(dict(slot=slot,phase=phase,before_hp=hp,after=actor,drawn_tiles=drawn))
 report=dict(passed=True,cases=rows)
 (OUT/'sorcerer-visibility.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
if __name__=='__main__':main()
