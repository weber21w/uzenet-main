"""Compare linked blade instructions with the preceding actual AVR binary."""
from pathlib import Path
import argparse,hashlib,json,random,re
import sfa_avr_model as avr

R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,default=R/'build/asm-blade-before');a=p.parse_args()
def table(path,name):
 text=re.sub(r'/\*.*?\*/','',path.read_text(),flags=re.S)
 body=re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',text,re.S)[1]
 return list(map(int,re.findall(r'\d+',body)))
offsets=table(R/'data/sprite-spanfmt.inc','barbSpriteOffsets')
sizes=[v&511 for v in table(R/'data/sprite-spanfmt.inc','barbSpriteBytes')]
widths=table(R/'data/sprite-ids.inc','sprite_widths');heights=table(R/'data/sprite-ids.inc','sprite_heights')
poses=(R/'data/BARB-SPR.DAT').read_bytes()
class Overlay(avr.AVR):
 def io_read(self,p):raise AssertionError('Blade kernel read IO')
 def io_write(self,p,v):raise AssertionError('Blade kernel wrote IO')
 def before_step(self):
  op=self.code[self.pc][1]
  assert op not in ('cli','sei'),'Blade kernel changed interrupt state'
  if op=='push':self.pushes+=1
  return False
def load(folder):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Overlay('three')
 symbols={v[-1]:int(v[0],16)&65535 for line in (folder/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
 cpu.flash[symbols['barbAsmSpriteWidths']:symbols['barbAsmSpriteWidths']+len(widths)]=bytes(widths)
 return cpu,symbols
old,osym=load(a.baseline_dir.resolve());new,nsym=load(R/'default');rng=random.Random(0x424c4144)
metrics={k:dict(calls=0,before_cycles=0,after_cycles=0) for k in ('all_rows','deferred','visible_only','visible_deferred')}
groups=0
for f,(offset,size) in enumerate(zip(offsets,sizes)):
 data=poses[offset:offset+size];headers=[];at=0
 for row in range(heights[f]):
  l,r=data[at:at+2];headers.append((l,r));at+=2
  if l!=255:at+=(r-l+3)//4
 for actor in (0,1):
  for flags in (0,12,128,140):
   x=(-20,56,190)[(f+actor+flags//4)%3];ay=(-40,32,100)[(f+actor+flags//4)%3]
   for visible_only in (False,True):
    for cpu,sym in ((old,osym),(new,nsym)):
     cpu.mem[:]=bytes(65536);cpu.mem[0x2000:0x2000+size]=data
     spr=sym['spr']+actor*6
     cpu.mem[spr:spr+6]=x.to_bytes(2,'little',signed=True)+ay.to_bytes(2,'little',signed=True)+bytes([f,flags])
     cursor=sym['workBuf']+502+actor*5;n=data[-1]
     cpu.mem[cursor:cursor+5]=(0x2000+size-n-3).to_bytes(2,'little')+bytes([n,data[-3],0])
    groups+=1
    for y in range(128):
     cursor=nsym['workBuf']+502+actor*5;saved_cursor=bytes(new.mem[cursor:cursor+5])
     ptr=int.from_bytes(saved_cursor[:2],'little');count=saved_cursor[2];row=saved_cursor[3]
     code=new.mem[ptr]&63
     next_row=new.mem[ptr+1] if code==62 else (row+(code>=48))&255
     deferred=bool(count and ((y-ay)&255)<next_row)
     sy=y-ay;visible=False
     if 5<=y and 0<=sy<heights[f]:
      l,r=headers[sy]
      lo=x+(widths[f]-r if flags&128 else l);hi=x+(widths[f]-l if flags&128 else r)
      visible=l!=255 and max(0,lo)<min(214,hi)
     if visible_only and not visible:continue
     line=bytes(rng.randrange(256) for _ in range(107));registers=[rng.randrange(256) for _ in range(32)]
     for cpu,sym in ((old,osym),(new,nsym)):
      cpu.mem[sym['barbAsmLineBuf']:sym['barbAsmLineBuf']+107]=line
      cpu.r[:]=registers;cpu.r[1]=0
      for reg,val in ((24,actor),(22,y),(20,0),(18,0),(16,214)):cpu.r[reg]=val
      saved=cpu.r[:];cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.pushes=0
      cpu.run(sym['BarbBladeRow'],-1)
      assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0
      assert not cpu.calls and not cpu.stack
     oc=osym['workBuf']+502+actor*5
     assert new.mem[cursor:cursor+5]==old.mem[oc:oc+5],('Cursor',f,actor,flags,y)
     assert new.mem[nsym['barbAsmLineBuf']:nsym['barbAsmLineBuf']+107]==old.mem[osym['barbAsmLineBuf']:osym['barbAsmLineBuf']+107],('Pixels',f,actor,flags,y)
     if deferred:
      assert new.pushes==0 and new.cycles<=old.cycles
      assert new.mem[cursor:cursor+5]==saved_cursor
      assert new.mem[nsym['barbAsmLineBuf']:nsym['barbAsmLineBuf']+107]==line
     for name,use in (('all_rows',not visible_only),('deferred',deferred and not visible_only),('visible_only',visible_only),('visible_deferred',visible_only and deferred)):
      if use:
       m=metrics[name];m['calls']+=1;m['before_cycles']+=old.cycles;m['after_cycles']+=new.cycles
assert metrics['all_rows']['after_cycles']<metrics['all_rows']['before_cycles']
report=dict(passed=True,rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 baseline_sha256=hashlib.sha256((a.baseline_dir/'BARBARIA.uze').read_bytes()).hexdigest(),poses=len(sizes),groups=groups,
 metrics=metrics,exact_pixels=True,exact_cursor=True,abi_preserved=True,interrupts_unchanged=True,deferred_without_stack=True,
 vertical_offsets=[-40,32,100],source_note='Separate all-row and visible-only histories for each pose/actor/facing/blood level. Visible-only histories do not advance cursors on empty or off-world actor rows.')
(R/'build/blade-probe-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
