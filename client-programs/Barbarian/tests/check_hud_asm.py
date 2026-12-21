"""Check the linked staggered HUD against independently rasterized health bars."""
from pathlib import Path
import hashlib,json,random,re
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
sym={p[-1]:int(p[0],16)&65535 for line in (O/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
class Hud(avr.AVR):
 def before_step(self):
  assert self.code[self.pc][1] not in ('cli','sei','in','out'),'HUD touched interrupt/IO control'
  if self.code[self.pc][1]=='push':self.pushes+=1
  if self.pc not in (sym['AudioRefill'],sym['BarbGraphicsWrite']):return False
  if self.pc==sym['AudioRefill']:self.refills+=1
  else:
   address=self.word(22)|(self.r[24]<<16)|(self.r[25]<<24);n=self.r[18];p=self.word(20)
   assert (n==80 or 2<=n<=24 and not n%2) and address+n<=27392
   self.spi[address:address+n]=self.mem[p:p+n];self.writes.append((address,n))
  for reg in list(range(18,28))+[30,31]:self.r[reg]=(reg*19+len(self.writes)*7)&255
  self.r[0]=179;self.r[1]=0;self.c=1;self.z=0;self.t=1;self.s=0
  self.pc=self.calls.pop();self.cycles+=4
  return False
cpu=Hud('three');rng=random.Random(0x48554433)
base=bytes((i*73+19)&255 for i in range(27392))
levels=[a|(b<<4) for a in range(13) for b in range(13)]
def band(life):
 pixels=[0]*160
 pixels[4:52]=[7]*48
 pixels[108:156]=[7]*48
 for x in range(4,4+4*(life&15)):pixels[x]=3
 for x in range(156-4*(life>>4),156):pixels[x]=3
 return bytes((pixels[x]<<4)|pixels[x+1] for x in range(0,160,2))
bands={v:band(v) for v in levels}
def paint(spi,life):
 for bank in (0,13696):
  for y in range(3):spi[bank+y*107+13:bank+y*107+93]=bands[life]
def run(life,heavy=0):
 cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0;cpu.r[24]=life;cpu.r[22]=heavy;saved=cpu.r[:]
 cpu.calls=[];cpu.stack=[];cpu.cycles=0;cpu.writes=[];cpu.refills=0;cpu.pushes=0
 cpu.run(sym['DrawHealth'],-1)
 assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0
 assert not cpu.stack and not cpu.calls
cases=0;initializations=0;updates=0;idle=0
for previous in [255]+levels:
 for life in levels:
  for phase in (0,1,2,3):
   cpu.mem[:]=bytes([165])*65536;cpu.mem[sym['barbHudShown']]=previous;cpu.mem[sym['barbHudPhase']]=phase
   cpu.spi=bytearray(base)
   if previous!=255:paint(cpu.spi,previous)
   expected=bytearray(cpu.spi);before_mem=bytes(cpu.mem)
   shown=previous
   if previous==255:shown=life
   elif phase==0:shown=(previous&240)|(life&15)
   elif phase==2:shown=(previous&15)|(life&240)
   changed=shown!=previous
   paint(expected,shown)
   run(life)
   assert cpu.mem[sym['barbHudShown']]==shown and cpu.mem[sym['barbHudPhase']]==phase+1
   assert cpu.spi==expected,('Pixels',previous,life,phase)
   allowed=bytearray(before_mem);allowed[sym['barbHudShown']]=shown;allowed[sym['barbHudPhase']]=phase+1
   if changed:allowed[sym['barbHudDeferred']]=0
   # Only the scratch row and scheduler bytes may change in SRAM.
   at=sym['barbAsmLineBuf'];allowed[at:at+107]=cpu.mem[at:at+107]
   assert cpu.mem==allowed,('Unexpected SRAM write',previous,life,phase)
   if changed:
    if previous==255:n,column=80,13
    else:
     old=((previous>>4) if phase==2 else (previous&15))*2
     new=((life>>4) if phase==2 else (life&15))*2
     n=abs(new-old);column=91-max(old,new) if phase==2 else 15+min(old,new)
    assert cpu.writes==[(bank+y*107+column,n) for y in range(3) for bank in (0,13696)]
    assert cpu.refills==1
    if previous==255:initializations+=1
    else:updates+=1
   else:
    assert not cpu.writes and not cpu.refills and not cpu.pushes
    idle+=1
   cases+=1
 # A stable request must catch up in at most four successive slots, including
 # wraparound of the independent render-phase byte.
for phase in (0,1,2,3,254,255):
 cpu.mem[sym['barbHudShown']]=204;cpu.mem[sym['barbHudPhase']]=phase
 cpu.spi=bytearray(base);paint(cpu.spi,204)
 for step in range(4):run(0x76)
 assert cpu.mem[sym['barbHudShown']]==0x76
 expected=bytearray(base);paint(expected,0x76);assert cpu.spi==expected

# A busy eligible slot performs no painting/refill and retries the same
# gauge. The third call must commit even under sustained overload. Validate
# every nonzero target level, both gauges, wraparound, and latest-value wins.
heavy_cases=0
for phase in (0,2,252,254):
 for level in range(1,12):
  cpu.mem[sym['barbHudShown']]=0xcc;cpu.mem[sym['barbHudPhase']]=phase
  cpu.mem[sym['barbHudDeferred']]=0;cpu.spi=bytearray(base);paint(cpu.spi,0xcc)
  requested=(0xc0|level) if not phase&2 else (level<<4)|12
  before=bytes(cpu.spi)
  for count in (1,2):
   run(requested,1)
   assert not cpu.writes and not cpu.refills and not cpu.pushes
   assert cpu.spi==before and cpu.mem[sym['barbHudShown']]==0xcc
   assert cpu.mem[sym['barbHudPhase']]==phase and cpu.mem[sym['barbHudDeferred']]==count
  run(requested,1)
  expected=bytearray(base);paint(expected,requested)
  assert cpu.spi==expected and len(cpu.writes)==6 and cpu.refills==1
  assert cpu.mem[sym['barbHudShown']]==requested and cpu.mem[sym['barbHudDeferred']]==0
  heavy_cases+=1
# A light retry must commit immediately and paint the current value, not an
# obsolete queued level. Reaching zero and initialization bypass all deferrals.
for phase in (0,2):
 for urgent in (False,True):
  cpu.mem[sym['barbHudShown']]=0xcc;cpu.mem[sym['barbHudPhase']]=phase
  cpu.mem[sym['barbHudDeferred']]=0;cpu.spi=bytearray(base);paint(cpu.spi,0xcc)
  run(0xaa,1);assert not cpu.writes
  requested=(0xc0 if phase==0 else 0x0c) if urgent else 0x99
  shown=(0xc0|(requested&15)) if phase==0 else ((requested&240)|12)
  run(requested,int(urgent))
  expected=bytearray(base);paint(expected,shown)
  assert cpu.spi==expected and len(cpu.writes)==6
  assert cpu.mem[sym['barbHudDeferred']]==0
  heavy_cases+=1
for phase in (0,1,2,3,254,255):
 for requested in (0x76,0,0xa0,0x0b):
  cpu.mem[sym['barbHudShown']]=0xcc;cpu.mem[sym['barbHudPhase']]=phase
  cpu.mem[sym['barbHudDeferred']]=0;cpu.spi=bytearray(base);paint(cpu.spi,0xcc)
  for step in range(8):run(requested,1)
  expected=bytearray(base);paint(expected,requested)
  assert cpu.spi==expected and cpu.mem[sym['barbHudShown']]==requested
  heavy_cases+=1
for phase in range(4):
 cpu.mem[sym['barbHudShown']]=255;cpu.mem[sym['barbHudPhase']]=phase
 cpu.mem[sym['barbHudDeferred']]=0;cpu.spi=bytearray(base)
 run(0xab,1);expected=bytearray(base);paint(expected,0xab)
 assert cpu.spi==expected and len(cpu.writes)==6
 heavy_cases+=1

# Render an exact packed-stage preview using bytes written by the AVR HUD.
from PIL import Image
world=(R/'data/BARB-GFX.DAT').read_bytes()[13696:27392]
cpu.spi=bytearray(world+world);cpu.mem[sym['barbHudShown']]=255;cpu.mem[sym['barbHudPhase']]=0
run(0x47)
palette=[int(v,16) for v in re.findall(r'0x([0-9a-fA-F]{2})',(R/'data/bg-defs.inc').read_text().split('bg_palettes',1)[1])][16:32]
assert len(palette)==16
img=Image.new('RGB',(160,128))
for y in range(128):
 for x in range(160):
  packed=cpu.spi[y*107+13+x//2];color=(packed&15) if x&1 else packed>>4;v=palette[color]
  img.putpixel((x,y),((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*85))
img.resize((640,512),Image.Resampling.NEAREST).save(R/'build/hud-preview.png')
report=dict(passed=True,heavy_cases=heavy_cases,maximum_heavy_deferrals=2,maximum_heavy_catchup_slots=8,urgent_zero_bypasses_budget=True,cases=cases,initializations=initializations,player_updates=updates,idle_cases=idle,
 rows=3,both_buffers_exact=True,background_rows_3_4_preserved=True,steel_index=7,blood_index=3,
 p1_drains_left=True,p2_drains_right=True,phase_cycle=['P1','rest','P2','rest'],
 maximum_catchup_slots=4,unchanged_without_writes=True,idle_without_stack=True,abi_preserved=True,
 initial_bytes=480,maximum_changed_player_bytes=144,one_point_change_bytes=12,maximum_guarded_burst=80,audio_refills_per_update=1,
 rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest())
(R/'build/hud-asm-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report,indent=2))
