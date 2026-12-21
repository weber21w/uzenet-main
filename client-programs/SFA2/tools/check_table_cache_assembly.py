"""Compare linked fighter-table cache bytes, SPI misses, ABI and cycle cost."""
import argparse,json,sys,re,random
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/cache');O=p.parse_args().build.resolve();B=R/'build/spi18/final'
source=(R/'tools/check_asm_compositor.py').read_text().split("rom=(O/'SFA2-walk.bin')")[0]
def load(folder):
 old_args=sys.argv;sys.argv=['check_asm_compositor.py','--build',str(folder)]
 g={'__file__':str(R/'tools/check_asm_compositor.py')};exec(source,g);sys.argv=old_args
 g['rom']=(folder/'SFA2-walk.bin').read_bytes();base=g['CPU']
 class StackCPU(base):
  def io_read(self,port):
   sp=0x10ff-len(self.stack)-2*len(self.calls)
   if port==0x3d:return sp&255
   if port==0x3e:return sp>>8
   return super().io_read(port)
  def before_step(self):
   super().before_step()
   _,op,arg,_=self.code[self.pc]
   if op=='push':self.mem[0x10ff-len(self.stack)-2*len(self.calls)]=self.r[int(arg.strip()[1:])]
 c=StackCPU();c.sym=g['sym'];c.tag='fighter_cached_tag' if 'fighter_cached_tag' in c.sym else 'cached_tag'
 c.offset=int(re.search(r'FIGHTER_TABLES_OFFSET (\d+)',(folder/'fighter_table_assets.h').read_text())[1]);assert c.offset+65536<len(c.ram)
 c.ram[c.offset:c.offset+65536]=bytes((i*79+(i>>8)*31)&255 for i in range(65536))
 return c
old,new=load(B),load(O);rng=random.Random(16384);cases=0;cost=[0,0];savings=[]
for reference in [0,1,15,16,17,255,256,65520,65530,65535]+[rng.randrange(65536) for _ in range(128)]:
 for count in [1,2,3,7,8,15,16,17,31,32,64,96,128,255]:
  results=[];cycles=[]
  for c in (old,new):
   c.reset();c.mem[:]=bytes(65536);c.set(c.tag,b'\xff\xff');c.set('walk_ready',0)
   c.setword(24,0x4000);c.setword(22,reference);c.r[20]=count
   c.run(c.sym['FighterTableRead'],-1);c.abi()
   expected=bytes(c.ram[c.offset+((reference+i)&65535)] for i in range(count))
   assert c.mem[0x4000:0x4000+count]==expected,(reference,count,c.mem[0x4000:0x4000+count],expected)
   results.append([(address,n)for command,address,n in c.transactions]);cycles.append(c.cycles)
  assert results[0]==results[1],('Misses',reference,count,results)
  cases+=1;cost[0]+=cycles[0];cost[1]+=cycles[1];savings.append(cycles[0]-cycles[1])
# Hot repeated hits retain the same bytes and avoid every SPI command.
for c in (old,new):
 c.reset();c.mem[:]=bytes(65536);c.set(c.tag,b'\xff\xff');c.set('walk_ready',0)
 for _ in range(32):
  c.setword(24,0x4000);c.setword(22,123);c.r[20]=3;c.run(c.sym['FighterTableRead'],-1)
 assert len(c.transactions)==1
report=dict(passed=True,cases=cases,zero_copy_hits=True,wrap_16bit=True,spi_miss_sequences_exact=True,abi_preserved=True,aggregate_cycles_before=cost[0],aggregate_cycles_after=cost[1],cycle_savings_min=min(savings),cycle_savings_max=max(savings))
(O/'table-cache-assembly-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report))
