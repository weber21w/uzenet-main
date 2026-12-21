"""Compare linked row preparation over full sequential pose/cursor histories."""
from pathlib import Path
import argparse,hashlib,json,random,re
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,default=R/'build/asm-prepare-before')
p.add_argument('--baseline-cursors',choices=('offset','pointer'),default='offset')
p.add_argument('--baseline-packed-phase',action='store_true');a=p.parse_args()
def table(path,name):
 text=re.sub(r'/\*.*?\*/','',path.read_text(),flags=re.S)
 return list(map(int,re.findall(r'\d+',re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',text,re.S)[1])))
offsets=table(R/'data/sprite-spanfmt.inc','barbSpriteOffsets')
sizes=[v&511 for v in table(R/'data/sprite-spanfmt.inc','barbSpriteBytes')]
poses=(R/'data/BARB-SPR.DAT').read_bytes()
class Prepare(avr.AVR):
 def before_step(self):
  assert self.code[self.pc][1] not in ('cli','sei','in','out'), 'Unexpected interrupt/IO operation'
  self.max_stack=max(self.max_stack,len(self.stack))
  return False
def load(folder):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Prepare('three');cpu.flash[:61440]=avr.rom_path(folder).read_bytes()[512:61952]
 sym={v[-1]:int(v[0],16)&65535 for line in (folder/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
 return cpu,sym
old,osym=load(a.baseline_dir.resolve());new,nsym=load(R/'default')
for name in ('spr','workBuf','barbAsmCount','barbAsmHistory','barbAsmSmallSwap','barbAsmPoseB'):
 assert osym[name]==nsym[name],('SRAM relocation needs explicit mapping',name)
rng=random.Random(0x50524550);calls=groups=before=after=old_stack=new_stack=0
for f in range(len(sizes)):
 for flags in (0,128):
  for buffer in (0,1):
   memory=bytearray(65536);memory[nsym['nextSprite']]=2;memory[nsym['barbAsmCount']+buffer]=2
   memory[0x3140:0x3142]=bytes([1,1])
   for i in (0,1):
    pose=f if i==0 else (f+17)%len(sizes)
    x=(-20,32,185)[(f+i)%3];ay=0 if i==0 else (32 if buffer else -25)
    current_flags=flags^(128 if i else 0)
    at=nsym['spr']+6*i
    memory[at:at+6]=x.to_bytes(2,'little',signed=True)+ay.to_bytes(2,'little',signed=True)+bytes([pose,current_flags])
    at=nsym['barbAsmHistory']+buffer*24+6*i
    memory[at:at+6]=(x+(-4 if i else 4)).to_bytes(2,'little',signed=True)+ay.to_bytes(2,'little',signed=True)+bytes([pose,current_flags^128])
    cache=nsym['workBuf'] if i==0 else nsym['barbAsmPoseB']
    memory[cache:cache+sizes[pose]]=poses[offsets[pose]:offsets[pose]+sizes[pose]]
   for cpu in (old,new):cpu.mem[:]=memory
   groups+=1
   for y in range(128):
    registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
    for cpu,sym in ((old,osym),(new,nsym)):
     cpu.r[:]=registers
     for reg,value in ((22,0x3000),(20,0x3100),(18,0x3110),(16,0x3120),(14,0x3140)):cpu.setword(reg,value)
     cpu.r[24]=y;cpu.r[12]=2;cpu.r[10]=buffer;saved=cpu.r[:]
     cpu.calls=[];cpu.stack=[];cpu.cycles=0;cpu.max_stack=0
     cpu.run(sym['BarbPrepareRows'],-1)
     assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0
     assert not cpu.calls and not cpu.stack
    normalized=bytearray(new.mem)
    for i in (0,1):
     at=0x3120+i*2;pointer=int.from_bytes(normalized[at:at+2],'little')
     if pointer and a.baseline_cursors=='offset':
      base=nsym['workBuf'] if i==0 else nsym['barbAsmPoseB']
      normalized[at:at+2]=(pointer-base).to_bytes(2,'little')
     at=0x3000+i*5
     if not a.baseline_packed_phase and normalized[at]<normalized[at+1]:
      data=int.from_bytes(normalized[at+2:at+4],'little');normalized[at+4]=normalized[data-2]
     elif not a.baseline_packed_phase:
      # Empty rows do not consume byte 4. Outside the source height it can
      # retain the preceding row's descriptor in either representation.
      normalized[at+4]=old.mem[at+4]
    assert old.mem==normalized,('Row/damage difference or nonequivalent cursor',f,flags,buffer,y,
        [(hex(at),x,z) for at,(x,z) in enumerate(zip(old.mem,normalized)) if x!=z][:12])
    before+=old.cycles;after+=new.cycles;calls+=1
    old_stack=max(old_stack,old.max_stack);new_stack=max(new_stack,new.max_stack)
assert new_stack<=old_stack
report=dict(passed=True,poses=len(sizes),groups=groups,row_calls=calls,actors=2,both_buffers=True,
 both_facings=True,flipped_history=True,negative_and_positive_y=True,exact_row_geometry_and_damage=True,equivalent_cursors=True,
 equivalent_row_descriptors=True,
 prepared_source_phase=True,
 abi_preserved=True,interrupts_unchanged=True,before_cycles=before,after_cycles=after,
 old_maximum_saved_register_bytes=old_stack,new_maximum_saved_register_bytes=new_stack,
 baseline_sha256=hashlib.sha256(avr.rom_path(a.baseline_dir).read_bytes()).hexdigest(),
 rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest())
(R/'build/prepare-history-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report,indent=2))
