"""Execute linked blood/contour code against original foreground GIF alpha.

Only guarded bus primitives are stubbed; compiled blood clipping, shared AVR
contour decoding, memset and prologue/epilogue all execute as linked.
"""
from pathlib import Path
import hashlib,json,random
from PIL import Image
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
sym={p[-1]:int(p[0],16)&65535 for line in (O/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
layout=json.loads((R/'data/platform-layout.json').read_text())
regions={r['name']:r['address'] for r in layout['regions']}
timeline=json.loads((R/'data/spi-timelines.json').read_text())
meta=json.loads((R/'data/blood.json').read_text())
fgbase=regions['runtime']+timeline['foreground_offset']
bloodbase=regions['runtime']+timeline['blood_offset']
edges=[]
for scene in ('plaine','foret','trone','arene','arene'):
 left=Image.open(R/f'reference/amiga-assets/foreground/{scene}ARBREG.gif').convert('RGBA')
 right=Image.open(R/f'reference/amiga-assets/foreground/{scene}ARBRED.gif').convert('RGBA')
 edges.append([(max(x for x in range(32) if left.getpixel((x*3//2,y))[3])+1,
   min(x for x in range(182,214) if right.getpixel((x*3//2-272,y))[3])) for y in range(80)])

class Blood(avr.AVR):
 def io_read(self,p):
  assert p in (61,62,63)
  return self.sp&255 if p==61 else self.sp>>8 if p==62 else 128
 def io_write(self,p,v):
  assert p in (61,62,63)
  if p==61:self.sp=(self.sp&65280)|v
  elif p==62:self.sp=(self.sp&255)|(v<<8)
  else:assert v&128
 def push_byte(self,v):self.mem[self.sp]=v;self.sp-=1
 def pop_byte(self):self.sp+=1;return self.mem[self.sp]
 def before_step(self):
  if self.pc not in self.bus:return False
  address=self.word(22)|(self.word(24)<<16);n=self.r[18];p=self.word(20)
  assert n and n<=107 and address+n<=131072
  if self.bus[self.pc]=='read':
   self.reads.append((address,n));self.mem[p:p+n]=self.spi[address:address+n]
  else:
   assert address+n<=41088,'Blood wrote outside frame/background buffers'
   self.spi[address:address+n]=self.mem[p:p+n]
  for reg in list(range(18,28))+[30,31]:self.r[reg]=(reg*23+len(self.reads)*7)&255
  self.r[0]=197;self.r[1]=0;self.c=1;self.z=0;self.s=0;self.t=1
  self.pc=self.calls.pop();self.cycles+=4
  return False

cpu=Blood('three');cpu.flash[:61440]=(O/'BARBARIN.UZE').read_bytes()[512:61952]
cpu.bus={sym[n]:'read' for n in ('BarbarianSpiReadBytes','BarbGraphicsRead')}
cpu.bus.update({sym[n]:'write' for n in ('BarbarianSpiWriteBytes','BarbGraphicsWrite')})
base=bytearray((i*73+19)&255 for i in range(131072))
base[fgbase:fgbase+400]=(R/'data/foreground.raw').read_bytes()
raw=(R/'data/blood.raw').read_bytes();base[bloodbase:bloodbase+len(raw)]=raw
rng=random.Random(0x4647424c)
def run(name,a,b=0):
 cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0
 cpu.r[24]=a;cpu.r[22]=b;saved=cpu.r[:]
 cpu.sp=0x10ff;cpu.calls=[];cpu.stack=[];cpu.cycles=0;cpu.reads=[]
 cpu.run(sym[name],-1)
 assert cpu.sp==0x10ff and not cpu.calls and not cpu.stack
 assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0,'ABI'

contours=0
for scene in (0,1,2,3,4,5,255):
 for y in range(256):
  cpu.mem[:]=bytes(65536);cpu.spi=bytearray(base);cpu.mem[sym['barbAsmScene']]=scene
  run('BarbForegroundEdges',y)
  wanted=edges[scene-1][y-32] if 1<=scene<=5 and 32<=y<112 else (0,214)
  assert (cpu.r[24],cpu.r[25])==wanted,(scene,y)
  assert cpu.reads==([(fgbase+(scene-1)*80+y-32,1)] if wanted!=(0,214) else [])
  contours+=1

cases=lookups=0
for scene in range(1,6):
 for frame in range(33):
  variant=(scene+frame)%9;index=variant*33+frame
  for mirror in (0,1):
   for floor in (0,1):
    for side in (0,1):
     origin=(18+frame%30) if not side else (170+frame%28)
     shift=(-128,-40,-16,0,32,127)[(frame+scene+side)%6]
     cpu.mem[:]=bytes(65536);cpu.spi=bytearray(base)
     for name,value,size in (('barbAsmScene',scene,1),('bloodVariant',variant,1),('bloodMirror',mirror,1),
         ('bloodY',shift&255,1),('bloodX',(origin-26)&65535,2),('back',13696,2)):
      at=sym[name];cpu.mem[at:at+size]=value.to_bytes(size,'little')
     expected=bytearray(base);reads=0;target=27392 if floor else 13696
     for x,y,w,h in meta['rectangles'][index]:
      if mirror:x=-x-w
      x+=origin;end=min(214,x+w);x=max(0,x)
      if x>=end:continue
      lo=x//2;hi=lo+(end-x)//2
      for row in range(h):
       dy=y+shift+row
       if not 24<=dy<118 or (dy>=110)!=bool(floor):continue
       l,r=lo,hi
       if (lo<20 or hi>88) and 32<=dy<112:
        reads+=1;el,er=edges[scene-1][dy-32];l=max(l,(el+1)//2);r=min(r,er//2)
       if l<r:expected[target+dy*107+l:target+dy*107+r]=bytes([0x33])*(r-l)
     run('BloodStamp',frame,floor)
     assert cpu.spi==expected,('Pixels',scene,frame,variant,mirror,floor,side,shift)
     assert len([a for a,n in cpu.reads if fgbase<=a<fgbase+400])==reads,'Contour reads'
     lookups+=reads;cases+=1
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest(),
 cases=cases,contour_cases=contours,foreground_lookups=lookups,oracle='Original GIF alpha',
 actual_blood_and_contour_instructions=True,both_sides=True,both_facings=True,
 airborne_and_persistent=True,abi_preserved=True,whole_spi_memory_exact=True)
(R/'build/blood-foreground-asm-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
