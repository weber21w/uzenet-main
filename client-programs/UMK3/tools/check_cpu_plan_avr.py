"""A CPU move choice is stable through its six-field physical input script.

This checks a correctness property of the adapted planner, not native AI
decision parity. MKDRONE chooses its attack routine before entering it.
"""
import argparse,hashlib,json,re,sys
from pathlib import Path
from avr_c_stack import CStack
from native_picture import asset_dir
from check_model_rules import seed
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,default=asset_dir());p.add_argument('--observe',action='store_true');a=p.parse_args();out=a.candidate.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):self.mem[32+p]=v
c=CPU('cpu-plan');sym={re.split(r'\.(?:lto_priv|isra|constprop)\.',v[-1])[0]:int(v[0],16)&65535 for l in (out/'MK.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
for offset,name in ((11,'cpu_tick'),(12,'cpu_plan'),(13,'cpu_guard'),(14,'cpu_seen'),(15,'cpu_special_cooldown')):sym[name]=sym['mk_load_bitmap']+offset
rom=(out/'MK.bin').read_bytes();uze=(out/'UMK3.UZE').read_bytes();assert uze[512:512+len(rom)]==rom;c.flash[:len(rom)]=rom
plans=bytes((32,64,66,32,64,66,32,0,129,32,0,129,32,0,129,32,0,129,64,0,80,128,32,40,128,0,130,128,0,130,128,0,129,128,0,144,32,64,65,32,64,66,64,0,65,128,0,144))
cases=0;failures=[]
def put(n,v,size=1):c.mem[sym[n]:sym[n]+size]=(v&((1<<(size*8))-1)).to_bytes(size,'little')
def call():
 c.r[:]=[0]*32;c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.mem[0x5d:0x5f]=bytes([255,16]);c.run(sym['CpuStep'],-1)
 assert c.sp()==4351 and c.r[1]==0 and c.mem[sym['__bss_end']:sym['__bss_end']+16]==bytes([165])*16
for f in range(1,9):
 for mirror in (False,True):
  for choice in (0,1):
   c.mem[256:4352]=bytes(4096);seed(c,sym,out);c.mem[sym['__bss_end']:sym['__bss_end']+16]=bytes([165])*16
   # Exercise the shipped Normal profile, including builds that retain its storage.
   if 'mk_difficulty' in sym:put('mk_difficulty',1)
   put('mk_game_mode',0);c.mem[sym['mk_fighter']:sym['mk_fighter']+2]=bytes([f,f]);c.mem[sym['mk_x']:sym['mk_x']+4]=(100 if mirror else 0).to_bytes(2,'little')+(0 if mirror else 100).to_bytes(2,'little')
   desired=16+choice*32;put('cpu_random',((desired-43)*241)&255);put('cpu_tick',7|((1-choice)<<7));call()
   if c.mem[sym['cpu_plan']]!=6 or c.mem[sym['cpu_tick']]!=(8|choice<<7):failures.append(dict(fighter=f,mirror=mirror,choice=choice,stage='commit',tick=c.mem[sym['cpu_tick']]))
   cases+=1
   toward=128 if mirror else 64;away=toward^192
   for step in range(6):
    put('cpu_random',32 if step%2==0 else 0);call();k=plans[(f-1)*6+choice*3+step//2]
    expected=(k&35)|(toward if k&128 else 0)|(away if k&64 else 0)|(256 if k&16 else 0)|(2048 if k&8 else 0)
    actual=int.from_bytes(c.mem[sym['mk_cpu_keys']:sym['mk_cpu_keys']+2],'little')
    if actual!=expected:failures.append(dict(fighter=f,mirror=mirror,choice=choice,step=step,expected=expected,actual=actual))
    cases+=1
r=dict(passed=not failures,uze_sha256=hashlib.sha256(uze).hexdigest(),cases=cases,failures=failures,checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='Actual linked adapted CPU planner: all8 fighters/both sides/both specials, real selection and all6 fields, alternating random-state changes, physical keys/cadence/stack. Original AI decisions and RNG remain separate work.')
(out/'cpu-plan-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(dict(passed=r['passed'],cases=cases,failures=len(failures),uze_sha256=r['uze_sha256']))
if not a.observe:assert r['passed'],failures[:4]
