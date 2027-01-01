"""Linked phase selector versus native rates and optional prior-ROM behavior."""
import argparse,hashlib,json,re,struct,sys
from pathlib import Path
from avr_spi_address import read_address
from avr_c_stack import CStack
from native_picture import asset_dir
from source_rockets import direction
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,default=asset_dir());p.add_argument('--reference',type=Path);a=p.parse_args()
paths={'new':a.candidate.resolve()}
if a.reference:paths['old']=a.reference.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:paths[profile]/('MK'+suffix)
class CPU(CStack,avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):self.mem[32+p]=v
def load(name):
 path=paths[name];c=CPU(name);c.sym={v[-1].split('.lto_priv.')[0]:int(v[0],16)&65535 for l in (path/'MK.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
 c.bank=(path/'MK.DAT').read_bytes();rom=(path/'MK.bin').read_bytes();assert (path/'UMK3.UZE').read_bytes()[512:512+len(rom)]==rom;c.flash[:len(rom)]=rom
 c.breakpoints={c.sym['Read']};c.reads=0;c.mem[256:4352]=bytes(4096)
 from check_model_rules import seed
 seed(c,c.sym,path);return c
new=load('new');old=load('old') if 'old' in paths else None
meta=json.loads((paths['new']/'specials.json').read_text());shots={q['engine_slot']:q for q in meta['projectiles']+meta['impacts']}
def put(c,n,p,value,size=1):
 pos=c.sym[n]+p*size;c.mem[pos:pos+size]=(value&((1<<(size*8))-1)).to_bytes(size,'little')
def call(c,p,f,projectile,age,breaking,vx=0,vy=0,death=0):
 put(c,'mk_fighter',p,f);put(c,'mk_projectile',p,projectile);put(c,'mk_projectile_age',p,age);put(c,'sky_break',p,breaking)
 pos=c.sym['mk_clone']+p*12;c.mem[pos:pos+12]=struct.pack('<iiHBB',vx,vy,0,0,death)
 c.r[:]=[0]*32;c.r[24]=p;c.calls=[];c.stack=[];c.c=c.z=c.t=c.s=c.n=0;c.mem[0x5d:0x5f]=bytes([255,16]);pc=c.sym['ShotPhase']
 for _ in range(8):
  c.run(pc,-1)
  if c.pc!=c.sym['Read']:break
  address=read_address(c,c.sym);dst=c.word(20);n=c.word(18)
  assert n==1 and address<len(c.bank),(address,n)
  c.mem[dst]=c.bank[address];c.reads+=1;c.pop();c.pop();pc=c.calls.pop()
 else:raise AssertionError('phase getter did not return')
 return c.r[24]
def compare(args,wanted):
 before=new.reads;actual=call(new,*args);reference=call(old,*args) if old else wanted
 assert actual==reference==wanted,(args,actual,reference,wanted)
 assert new.reads-before==int(args[2]!=7),'non-rocket phases must use exactly one table byte'
cases=0
for player in (0,1):
 # Preserve every formerly defined active kind, including the impact-art
 # kinds used as harmless remote probes by existing native fixtures.
 for kind in range(1,18):
  if kind in (4,6):continue
  q=shots[kind];rate=q['animation_rate'];count=q['frames']-1
  for age in range(256):
   wanted=0 if age<2 else min(1+(age-2)//rate,count) if kind==2 else 1+(age-2)//rate%count
   compare((player,1,kind+1,age,129),wanted);cases+=1
 for breaking in range(256):
  wanted=1+int(((breaking&127)-1)/3) if breaking else 0
  compare((player,2,5,255-breaking,breaking),wanted);cases+=1
 for fighter in range(1,9):
  for breaking in range(256):
   compare((player,fighter,0,255-breaking,breaking),int((breaking-1)/4));cases+=1
 for vx in (-0xb3333,-0x33333,0,0x33333,0xb3333):
  for vy in (-0x60000,-0x10000,0,0x10000,0x60000):
   for death in (0,1,2):
    for age in (0,1,2,3,4,5,8,31,128,255):
     wanted=direction(vx,vy)*2+((age//3 if death else age)&1)
     compare((player,6,7,age,0,vx,vy,death),wanted);cases+=1
report=dict(passed=True,uze_sha256=hashlib.sha256((paths['new']/'UMK3.UZE').read_bytes()).hexdigest(),
 reference_uze_sha256=hashlib.sha256((paths['old']/'UMK3.UZE').read_bytes()).hexdigest() if old else None,
 cases=cases,spi_reads=new.reads,scope='Actual linked selector: all byte ages of every active native/probe kind, all sky-break byte values, ended/empty shots for every supported fighter, both players and velocity-dependent rocket angles. Prior-ROM comparison is additional when provided; no whole-game or hardware claim.')
(paths['new']/'shot-phases-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
