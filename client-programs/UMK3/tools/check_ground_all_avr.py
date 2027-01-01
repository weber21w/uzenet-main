"""Eight-fighter ground cache, every byte age, both players and repeated queries."""
import argparse,hashlib,json,sys
from pathlib import Path
from avr_spi_address import read_address
from avr_c_stack import CStack
from native_picture import asset_dir
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--diagnostic',action='store_true');p.add_argument('--candidate',type=Path,default=asset_dir());a=p.parse_args();out=a.candidate.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):self.mem[32+p]=v
c=CPU('ground-all');c.sym={v[-1].split('.lto_priv.')[0]:int(v[0],16)&65535 for l in (out/'MK.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
from check_artifact_binding import identify
binding=identify(out,diagnostic=a.diagnostic)
rom=(out/'MK.bin').read_bytes();c.flash[:len(rom)]=rom;c.bank=(out/'MK.DAT').read_bytes();c.reads=c.read_bytes=0
from check_model_rules import seed
seed(c,c.sym,out)
c.breakpoints={c.sym['Read']}
def invoke():
 pc=c.sym['NativeGroundFrame']
 for _ in range(8):
  c.run(pc,-1)
  if c.pc!=c.sym['Read']:return
  address=read_address(c,c.sym);dst=c.word(20);n=c.word(18)
  assert n in (2,4,5) and address+n<=len(c.bank),(address,n)
  c.mem[dst:dst+n]=c.bank[address:address+n];c.reads+=1;c.read_bytes+=n
  assert c.calls;c.pop();c.pop();pc=c.calls.pop()
 raise AssertionError('Ground getter did not finish')
meta=json.loads((out/'ground.json').read_text())['fighters'];assert len(meta)==8
roster=(1,2,3,5,6,4,7,8);cases=0;repeats=0
for order in (range(8),reversed(range(8))):
 for slot in order:
  f=roster[slot]
  for player in (0,1):
   for state,r in meta[slot]['states'].items():
    assert 0<r['length']<=255
    for age in range(256):
     expected=r['poses'][min(age,r['length']-1)]
     for repeat in (0,1):
      c.mem[c.sym['mk_fighter']+player]=f;c.r[:]=[0]*32;c.r[24]=player;c.r[22]=int(state);c.r[20]=age;c.calls=[];c.stack=[];c.mem[0x5d:0x5f]=bytes([255,16]);c.c=c.z=c.t=c.s=c.n=0
      c.mem[c.sym['__bss_end']:c.sym['__bss_end']+16]=bytes([165])*16
      before=c.reads;invoke();got=c.word(24)
      assert got==expected,(f,player,state,age,repeat,got,expected)
      assert c.mem[c.sym['__bss_end']:c.sym['__bss_end']+16]==bytes([165])*16
      if repeat:assert c.reads==before,('unchanged frame reread SPI',f,player,state,age);repeats+=1
      assert c.sp()==4351 and not c.calls and c.r[1]==0
      cases+=1
r=dict(passed=True,**binding,fighters=list(roster),byte_ages=[0,255],players=[0,1],checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),cases=cases,repeated_queries_without_spi=repeats,spi_reads=c.reads,spi_bytes=c.read_bytes,scope='Actual linked ground getters versus exported native ground scripts for all eight fighters, both players, every age0..255, forward/reverse fighter order and repeat-cache hits. Unified SRAM stack is used; full video/IRQ nesting and complete game parity require separate checks.')
(out/'ground-all-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
