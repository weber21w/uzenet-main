"""Compare linked pair blitters on every real pose row and source phase."""
from pathlib import Path
import argparse,hashlib,json,random,re
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,required=True);p.add_argument('--entry',choices=('raw','ready'),default='raw');a=p.parse_args()
def table(path,name):
 text=re.sub(r'/\*.*?\*/','',path.read_text(),flags=re.S)
 return list(map(int,re.findall(r'\d+',re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',text,re.S)[1])))
offsets=table(R/'data/sprite-spanfmt.inc','barbSpriteOffsets')
heights=table(R/'data/sprite-ids.inc','sprite_heights');data=(R/'data/BARB-SPR.DAT').read_bytes()
class Blend(avr.AVR):
 def before_step(self):
  assert self.code[self.pc][1] not in ('in','out','cli','sei','push','pop'),'Pair kernel changed IO/IRQ state or saved registers'
  return False
def load(folder):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 return Blend('three'),avr.symbols('three')
new,ns=load(R/'default');old,os=load(a.baseline_dir.resolve());rng=random.Random(0x5452414e)
groups={str(f):dict(cases=0,pairs=0,transparent_pairs=0,before_cycles=0,after_cycles=0) for f in range(len(offsets))}
def check(source,pixels,n,first,reverse,f):
 palette=[0,3,7,15];dest=0x2fe;src=0x4fd;lut=(ns['barbAsmComposePairs']&65280)+224
 original=bytes(rng.randrange(256) for _ in range(n));expected=bytearray(original)
 transparent=0
 for i in range(n):
  at=first+(-2 if reverse else 2)*i
  pair=(pixels[at+1],pixels[at]) if reverse else (pixels[at],pixels[at+1])
  transparent+=not any(pair)
  if pair[0]:expected[i]=(expected[i]&15)|(palette[pair[0]]<<4)
  if pair[1]:expected[i]=(expected[i]&240)|palette[pair[1]]
 memory=bytearray([165])*65536;memory[dest:dest+n]=original;memory[src:src+len(source)]=source
 for code in range(16):
  x,y=divmod(code,4)
  if reverse:x,y=y,x
  mask=(0 if x else 240)|(0 if y else 15)
  memory[lut+2*code:lut+2*code+2]=bytes([(palette[x]<<4)|palette[y],mask])
 assert memory[lut:lut+2]==b'\0\xff'
 registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
 for cpu,sym in ((old,os),(new,ns)):
  cpu.mem[:]=memory;cpu.r[:]=registers;cpu.stack=[];cpu.calls=[];cpu.cycles=0
  for reg,value in ((24,dest),(22,src),(20,lut),(18,first|((n|(128 if reverse else 0))<<8))):cpu.setword(reg,value)
  if cpu is new:cpu.r[21]=rng.randrange(256)
  saved=cpu.r[:]
  if cpu is new and a.entry=='ready':cpu.t=int(reverse);cpu.r[19]&=127
  cpu.run(sym['BarbBlendPairsReady'] if cpu is new and a.entry=='ready' else sym.get('BarbBlendPairsRaw') or sym['BarbBlendPairs'],-1)
  assert cpu.mem[dest:dest+n]==expected,(f,first,n,reverse)
  assert cpu.r[1]==0 and cpu.r[2:18]==saved[2:18]
  if 'BarbBlendPairsRaw' in sym:
   assert cpu.word(28)==src+((first+(-2 if reverse else 2)*(n-1))//4)
  else:assert cpu.r[28:30]==saved[28:30]
  assert not cpu.stack and not cpu.calls
 assert old.mem==new.mem,'Out-of-range write'
 if a.entry=='ready':assert new.cycles<=old.cycles,('Ready slowdown',f,first,n,reverse)
 g=groups[str(f)];g['cases']+=1;g['pairs']+=n;g['transparent_pairs']+=transparent
 g['before_cycles']+=old.cycles;g['after_cycles']+=new.cycles
for f,(offset,height) in enumerate(zip(offsets,heights)):
 pos=offset
 for y in range(height):
  left,right=data[pos:pos+2];pos+=2
  if left==255:continue
  width=right-left;count=(width+3)//4;source=data[pos:pos+count];pos+=count
  pixels=[(source[x//4]>>(6-2*(x%4)))&3 for x in range(width)]
  for phase in range(4):
   n=(width-phase)//2
   if n<1:continue
   for reverse in (False,True):check(source,pixels,n,phase+2*(n-1) if reverse else phase,reverse,f)
# Long transparent runs, including single-pair exits and page boundaries.
for n in range(1,25):
 for phase in range(4):
  for reverse in (False,True):check(bytes(16),[0]*64,n,phase+2*(n-1) if reverse else phase,reverse,0)
totals={key:sum(g[key] for g in groups.values()) for key in ('cases','pairs','transparent_pairs','before_cycles','after_cycles')}
assert totals['after_cycles']<totals['before_cycles'],totals
report=dict(passed=True,entry=a.entry,rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 baseline_sha256=hashlib.sha256(avr.rom_path(a.baseline_dir).read_bytes()).hexdigest(),
 poses=len(offsets),source_phases=4,both_facings=True,independent_pixel_oracle=True,whole_memory_exact=True,
 abi_preserved=True,interrupts_unchanged=True,transparent_runs=True,zero_palette_contract=True,groups=groups,**totals)
report.update(palette_alignment=32,fixed_palette_page=ns['barbAsmComposePairs']>>8,
 ignored_table_high_argument=True,saved_register_bytes=0,private_y_cursor=True)
(R/('build/real-pose-blends-ready-check.json' if a.entry=='ready' else 'build/real-pose-blends-check.json')).write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='groups'},indent=2))
