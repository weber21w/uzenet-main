"""Run linked AVR span/blade instructions against independent source pixels.

SPI/audio calls are ABI-clobbering stubs. Native CUzeBox tests separately
exercise the real raster guard, mixer, interrupts and complete framebuffer.
"""
from pathlib import Path
import argparse,hashlib,json,random,re
import subprocess
from PIL import Image
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
parser=argparse.ArgumentParser();parser.add_argument('--baseline-dir',type=Path)
parser.add_argument('--baseline-cursors',choices=('offset','pointer'),default='offset')
parser.add_argument('--baseline-packed-phase',action='store_true')
parser.add_argument('--baseline-bound-format',choices=('quad','margin2'),default='quad');args=parser.parse_args()
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
sym={p[-1]:int(p[0],16)&65535 for line in (O/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
assert not sym['barbAsmComposePairs']&31,'Pair tables lost their alignment'
def table(path,name):
 text=re.sub(r'/\*.*?\*/','',path.read_text(),flags=re.S)
 body=re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',text,re.S)[1]
 return list(map(int,re.findall(r'\d+',body)))
offsets=table(R/'data/sprite-spanfmt.inc','barbSpriteOffsets')
sizes=[v&511 for v in table(R/'data/sprite-spanfmt.inc','barbSpriteBytes')]
colors=table(R/'data/sprite-spanfmt.inc','barbSpriteOraclePalettes')
widths=table(R/'data/sprite-ids.inc','sprite_widths');heights=table(R/'data/sprite-ids.inc','sprite_heights')
assert max(widths)<=64,'Source phase no longer fits in six bits'
poses=(R/'data/BARB-SPR.DAT').read_bytes()
steel=list(json.loads((R/'data/steel-masks.json').read_text()).values())
blood=list(json.loads((R/'data/blade-masks.json').read_text()).values())
foreground=(R/'data/foreground.raw').read_bytes()
runtime=json.loads((R/'data/spi-timelines.json').read_text())
regions={r['name']:r['address'] for r in json.loads((R/'data/platform-layout.json').read_text())['regions']}
fgbase=regions['runtime']+runtime['foreground_offset']
decoded=[];headers=[]
for f,(w,h) in enumerate(zip(widths,heights)):
 pos=offsets[f];pixels=[[0]*w for _ in range(h)];rows=[]
 for y in range(h):
  l,r=poses[pos:pos+2];pos+=2;rows.append((l,r,pos-offsets[f]))
  if l==255:continue
  for x in range(l,r):pixels[y][x]=(poses[pos+(x-l)//4]>>(6-2*((x-l)%4)))&3
  pos+=(r-l+3)//4
 decoded.append(pixels);headers.append(rows)
for f,points in enumerate(steel):
 for x,y in points:
  l,r,_=headers[f][y]
  assert l!=255 and l<=x<r,('Steel outside source row',f,x,y,l,r)
bounds=[]
for f,pixels in enumerate(decoded):
 ys=[y for y,row in enumerate(pixels) if any(row)]+[y for x,y in steel[f]]
 bounds.append((min(ys),max(ys)+1) if ys else (0,0))
assert table(R/'data/sprite-spanfmt.inc','barbSpriteYBounds')==[v for pair in bounds for v in pair]
# The same-pose repair fast path uses the decoded header to reject rows outside
# these flash bounds. Prove that assumption for every row in the real bank.
for f,rows in enumerate(headers):
 for y,(left,right,_) in enumerate(rows):
  assert left==255 or bounds[f][0]<=y<bounds[f][1],('Header outside Y bounds',f,y,left,right)
edges=[]
for scene in ('plaine','foret','trone','arene','arene'):
 left=Image.open(R/f'reference/amiga-assets/foreground/{scene}ARBREG.gif').convert('RGBA')
 right=Image.open(R/f'reference/amiga-assets/foreground/{scene}ARBRED.gif').convert('RGBA')
 edges.append([(max(x for x in range(32) if left.getpixel((x*3//2,y))[3])+1,
   min(x for x in range(182,214) if right.getpixel((x*3//2-272,y))[3])) for y in range(80)])
rng=random.Random(0x41534d)
class Compositor(avr.AVR):
 def io_read(self,p):raise AssertionError('Unexpected IO read')
 def io_write(self,p,v):raise AssertionError('Unexpected IO write')
 def before_step(self):
  assert self.code[self.pc][1] not in ('cli','sei'),'Compositor changed interrupt state'
  names=self.syms
  if self.pc not in (names['AudioRefill'],names['BarbGraphicsRead'],names['BarbGraphicsWrite']):return False
  if self.pc==names['BarbGraphicsRead']:
   a=self.word(22)|(self.r[24]<<16);n=self.r[18];p=self.word(20)
   assert n and a+n<=131072
   self.reads.append((a,n));self.mem[p:p+n]=self.spi[a:a+n]
  elif self.pc==names['BarbGraphicsWrite']:
   a=self.word(22)|(self.r[24]<<16);n=self.r[18];p=self.word(20)
   assert n and a+n<=131072
   self.writes.append((a,bytes(self.mem[p:p+n])));self.spi[a:a+n]=self.mem[p:p+n]
  else:self.refills+=1
  # All call-clobbered registers may change. The ABI requires r1 to be zero.
  for r in list(range(18,28))+[30,31]:self.r[r]=(r*31+self.refills*7)&255
  self.r[0]=173;self.r[1]=0;self.c=1;self.z=0;self.t=1;self.s=0
  self.pc=self.calls.pop();self.cycles+=4
  return False
cpu=Compositor('three');cpu.syms=sym
cpu.flash[sym['barbAsmSpriteWidths']:sym['barbAsmSpriteWidths']+len(widths)]=bytes(widths)
cpu.spi=bytearray(131072);cpu.spi[fgbase:fgbase+400]=foreground
world=bytes(rng.randrange(256) for _ in range(13696));cpu.spi[regions['background']:regions['background']+13696]=world
cases=cycles=maximum=0
span_pixel_paths={k:0 for k in ('paired_even','paired_tail','single_only','leading_only')}
span_baseline=None;span_metrics=dict(cases=0,before_cycles=0,after_cycles=0)
if args.baseline_dir:
 old=args.baseline_dir.resolve();avr.artifact=lambda profile,suffix:old/('Barbarian'+suffix)
 span_baseline=Compositor('three');span_baseline.syms=avr.symbols('three')
 avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
 for name in ('spr','workBuf','barbAsmComposePairs','barbAsmLineBuf','nextSprite','barbAsmScene','barbAsmBack'):
  assert sym[name]==span_baseline.syms[name],('Span comparison requires matching SRAM layout',name)
 span_baseline.flash[:61440]=avr.rom_path(old).read_bytes()[512:61952]
 span_baseline.spi=bytearray(131072)
for case in range(1600):
 cpu.mem[:]=bytes(65536);cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0
 cpu.calls=[];cpu.stack=[];cpu.cycles=0;cpu.reads=[];cpu.writes=[];cpu.refills=0
 scene=case%7;y=[0,4,5,24,31,32,60,80,109,110,111,112,127][case%13]
 if case%3:y=rng.randrange(128)
 start=0 if case%4==0 else rng.randrange(107);end=107 if case%4==0 else rng.randrange(start+1,108)
 count=case%5;actors=[]
 cpu.mem[sym['barbAsmScene']]=scene;cpu.mem[sym['nextSprite']]=count
 cpu.mem[sym['barbAsmBack']:sym['barbAsmBack']+2]=(13696 if case&1 else 0).to_bytes(2,'little')
 for i in range(count):
  f=(case*3+i*17)%len(widths);flags=(128 if rng.randrange(2) else 0)|(i&1)|((case%4)<<2)
  x=rng.randrange(-55,235);ay=y-rng.randrange(-3,heights[f]+3);actors.append((f,flags,x,ay))
  p=sym['spr']+i*6;cpu.mem[p:p+6]=x.to_bytes(2,'little',signed=True)+ay.to_bytes(2,'little',signed=True)+bytes([f,flags])
  cache=0x2000+i*0x300;data=poses[offsets[f]:offsets[f]+sizes[f]];cpu.mem[cache:cache+len(data)]=data
  sy=y-ay;l=r=0;dataoff=0;sourceleft=255
  if 0<=sy<heights[f]:
   sourceleft,sourceend,dataoff=headers[f][sy]
   if sourceleft!=255:
    lo=x+(widths[f]-sourceend if flags&128 else sourceleft)
    hi=x+(widths[f]-sourceleft if flags&128 else sourceend)
    lo=max(0,lo);hi=min(214,hi)
    if lo<hi:l,r=lo,hi
  phase=sourceleft
  if l<r:
   sx=widths[f]-1-(l-x) if flags&128 else l-x
   phase=(sx-sourceleft)|(flags&128)
   assert 0<=(phase&127)<64
  p=0x3000+i*5;cpu.mem[p:p+5]=bytes([l,r])+(cache+dataoff).to_bytes(2,'little')+bytes([phase])
  palette=[0]+colors[f*3:f*3+3]
  if flags&1:palette=[6 if c==1 else 9 if c==2 else c for c in palette]
  for code in range(16):
   a,b=code>>2,code&3
   if flags&128:a,b=b,a
   blend=(((0 if a else 240)|(0 if b else 15))<<8)|(palette[a]<<4)|palette[b]
   p=sym['barbAsmComposePairs']+i*32+code*2;cpu.mem[p:p+2]=blend.to_bytes(2,'little')
  if i<2:
   p=sym['workBuf']+502+i*5;n=data[-1]
   cpu.mem[p:p+5]=(cache+len(data)-n-3).to_bytes(2,'little')+bytes([n,data[-3],0])
 expected=bytearray(world[y*107+start:y*107+end]);cl,cr=start*2,end*2
 if 1<=scene<=5 and 32<=y<112:
  left,right=edges[scene-1][y-32];cl=max(cl,left);cr=min(cr,right)
 for i,(f,flags,x,ay) in enumerate(actors):
  sy=y-ay
  if not 0<=sy<heights[f]:continue
  l,r=cpu.mem[0x3000+i*5:0x3000+i*5+2]
  if max(l,cl)>=min(r,cr):continue
  def paint(dx,c):
   at=dx//2-start
   expected[at]=(expected[at]&240)|c if dx&1 else (expected[at]&15)|(c<<4)
  for dx in range(max(l,cl),min(r,cr)):
   sx=widths[f]-1-(dx-x) if flags&128 else dx-x;code=decoded[f][sy][sx]
   if code:
    c=colors[f*3+code-1]
    if flags&1:c=6 if c==1 else 9 if c==2 else c
    paint(dx,c)
  if i<2:
   red=blood[f][:(7*((flags>>2)&3)+2)//3]
   for sx,by in steel[f]:
    dx=x+(widths[f]-1-sx if flags&128 else sx)
    if by==sy and cl<=dx<cr:paint(dx,3 if [sx,by] in red else 7)
 # Repeat the same row, then a narrower span, after the blade cursor advanced.
 for repeat in range(3):
  begin=start if repeat<2 else start+(end-start)//2
  for i in range(count):
   lo,hi=cpu.mem[0x3000+i*5:0x3000+i*5+2]
   lo=max(lo,cl,begin*2);hi=min(hi,cr)
   if lo>=hi:continue
   remaining=hi-(lo+(lo&1))
   key=('paired_tail' if hi&1 else 'paired_even') if remaining>=2 else ('single_only' if remaining else 'leading_only')
   span_pixel_paths[key]+=1
  cpu.reads=[];cpu.writes=[];cpu.refills=0;cpu.cycles=0
  cpu.r[24]=y;cpu.r[22]=begin;cpu.r[20]=end;cpu.setword(18,0x3000)
  if span_baseline:
   span_baseline.mem[:]=cpu.mem;span_baseline.spi[:]=cpu.spi;span_baseline.r[:]=cpu.r
   span_baseline.reads=[];span_baseline.writes=[];span_baseline.refills=0;span_baseline.cycles=0
   span_baseline.calls=[];span_baseline.stack=[]
  saved=cpu.r[:];cpu.run(sym['ComposeSpan'],-1)
  assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0,('ABI',case)
  assert not cpu.stack and not cpu.calls
  assert cpu.refills==0 and len(cpu.writes)==1,(case,cpu.refills,cpu.writes)
  # Interior spans need no column-mask transaction; boundary spans still do.
  need_edges=1<=scene<=5 and 32<=y<112 and (begin*2<39 or end*2>176)
  assert len(cpu.reads)==1+int(need_edges),('Column reads',case,repeat,cpu.reads)
  address=(13696 if case&1 else 0)+y*107+begin
  assert cpu.writes==[(address,bytes(expected[begin-start:]))],('Pixels',case,repeat,scene,y,begin,end,actors,cpu.writes,expected)
  if span_baseline:
   span_baseline.run(span_baseline.syms['ComposeSpan'],-1)
   assert span_baseline.reads==cpu.reads and span_baseline.writes==cpu.writes
   assert span_baseline.mem==cpu.mem and span_baseline.spi==cpu.spi,('Span memory',case,repeat)
   assert cpu.cycles<=span_baseline.cycles,('Span slowdown',case,repeat,cpu.cycles,span_baseline.cycles)
   span_metrics['cases']+=1;span_metrics['before_cycles']+=span_baseline.cycles;span_metrics['after_cycles']+=cpu.cycles
  cases+=1;cycles+=cpu.cycles;maximum=max(maximum,cpu.cycles)

# Empty blade cursors must exit before the register-save prologue, including
# after the final mask row has been consumed. Preserve the caller's ABI.
for actor in range(2):
 cpu.mem[sym['workBuf']+502+actor*5+2]=0
 cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0;cpu.r[24]=actor
 cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.refills=0;cpu.reads=[];cpu.writes=[]
 saved=cpu.r[:];cpu.run(sym['BarbBladeRow'],-1)
 assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0
 assert not cpu.stack and not cpu.calls and not cpu.reads and not cpu.writes and not cpu.refills
 assert cpu.cycles<=25,('Empty blade fast path',actor,cpu.cycles)

cpu.flash[sym['barbAsmSpriteHeights']:sym['barbAsmSpriteHeights']+len(heights)]=bytes(heights)
cpu.flash[sym['barbAsmSpriteYBounds']:sym['barbAsmSpriteYBounds']+len(bounds)*2]=bytes(v for pair in bounds for v in pair)
row_baseline=None;row_metrics={k:dict(cases=0,before_cycles=0,after_cycles=0) for k in ('all','same_pose','other')}
if args.baseline_dir:
 old=args.baseline_dir.resolve();avr.artifact=lambda profile,suffix:old/('Barbarian'+suffix)
 row_baseline=avr.AVR('three');avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
 oldsym={p[-1]:int(p[0],16)&65535 for line in (old/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
 for name in ('spr','workBuf','barbAsmCount','barbAsmHistory','barbAsmSmallSwap','barbAsmPoseB','barbAsmPoseSmall','barbAsmPoseLarge'):
  assert sym[name]==oldsym[name],('Baseline SRAM relocation requires explicit mapping',name)
 row_baseline.flash[:61440]=avr.rom_path(old).read_bytes()[512:61952]
row_cases=0;same_pose_repairs=0;cached_bound_repairs=0
repair_comparison=dict(before_bytes=0,after_bytes=0,narrower=0,wider=0,equal=0)
for case in range(1800):
 cpu.mem[:]=bytes(65536);cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0
 cpu.stack=[];cpu.calls=[];cpu.refills=0;cpu.reads=[];cpu.writes=[];cpu.cycles=0
 current=case%5;old=(case//5)%5;count=max(current,old);buffer=case&1;pad=0;repairs_before=same_pose_repairs
 y=0 if case%7==0 else rng.randrange(128);swap=case&1
 cpu.mem[sym['nextSprite']]=current;cpu.mem[sym['barbAsmCount']+buffer]=old;cpu.mem[sym['barbAsmSmallSwap']]=swap
 bounds_valid=(case>>2)&3;cpu.mem[sym['barbAsmBoundsValid']+buffer]=bounds_valid
 for i in range(2):
  address=sym['barbAsmRowBounds']+buffer*160+i*80 if bounds_valid>>i&1 else 0
  at=sym['barbAsmOldBounds']+i*2;cpu.mem[at:at+2]=address.to_bytes(2,'little')
 expected_rows=[];expected_left=[];expected_right=[];expected_cursor=[];current_actors=[]
 cursor_bases={};cursor_offsets={}
 for i in range(count):
  dirty=rng.randrange(4) if pad else rng.randrange(2);cpu.mem[0x3140+i]=dirty
  left,right=107,0;row=bytearray(5);cursor=rng.randrange(600);valid=False
  if i<current:
   cache=sym['workBuf'] if i==0 else sym['barbAsmPoseB'] if i==1 else sym['barbAsmPoseSmall'] if ((i==3)^swap) else sym['barbAsmPoseLarge']
   limit=502 if i<2 else 56 if ((i==3)^swap) else 141
   candidates=[f for f in range(len(sizes)) if sizes[f]<=limit]
   f=candidates[(case*7+i*17)%len(candidates)]
   flags=128 if rng.randrange(2) else 0;x=rng.randrange(-90,285);ay=rng.randrange(-90,145)
   if case%3:ay=y-rng.randrange(heights[f])
   current_actors.append((f,flags,x,ay))
   p=sym['spr']+i*6;cpu.mem[p:p+6]=x.to_bytes(2,'little',signed=True)+ay.to_bytes(2,'little',signed=True)+bytes([f,flags])
   cpu.mem[cache:cache+sizes[f]]=poses[offsets[f]:offsets[f]+sizes[f]]
   sy=y-ay
   if 0<=sy<heights[f]:
    l,r,dataoff=headers[f][sy];cursor=0 if y==0 or case%4==0 else dataoff-2
    row[2:4]=(cache+dataoff).to_bytes(2,'little');row[4]=l
    cursor_bases[i]=cache;cursor_offsets[i]=cursor
    cursor=cache+cursor if cursor else 0
    expected_cursor.append(cache+dataoff+(0 if l==255 else (r-l+3)//4));valid=True
    if l!=255:
     lo=x+(widths[f]-r if flags&128 else l);hi=x+(widths[f]-l if flags&128 else r)
     lo=max(0,lo);hi=min(214,hi)
     if lo<hi:
      row[:2]=bytes([lo,hi])
      sx=widths[f]-1-(lo-x) if flags&128 else lo-x
      row[4]=(sx-l)|(flags&128)
      if dirty:left,right=lo//2,(hi+1)//2
  if not valid:expected_cursor.append(cursor)
  cpu.mem[0x3120+i*2:0x3122+i*2]=cursor.to_bytes(2,'little')
  if i<old:
   f=(case*3+i*11)%len(sizes);x=rng.randrange(-100,290);ay=rng.randrange(-90,145)
   if case%2:ay=y-rng.randrange(heights[f])
   if i<current and case%2==0:f,_,_,ay=current_actors[i]
   flags=rng.randrange(256)
   p=sym['barbAsmHistory']+buffer*24+i*6
   cpu.mem[p:p+6]=x.to_bytes(2,'little',signed=True)+ay.to_bytes(2,'little',signed=True)+bytes([f,flags])
   if i<2:
    at=sym['barbAsmRowBounds']+buffer*160+i*80
    cpu.mem[at:at+80]=bytes([255])*80
    for sy,(l,r,_) in enumerate(headers[f]):
     if l!=255:cpu.mem[at+sy]=(min(l//2,15)<<4)|min((widths[f]-r)//2,15)
   actor_pad=0
   top,bottom=bounds[f]
   if dirty and top<=y-ay<bottom:
    lo,hi=x-actor_pad,x+widths[f]+actor_pad
    if not actor_pad and y-ay<heights[f] and i<current and (f,ay)==(current_actors[i][0],current_actors[i][3]):
     same_pose_repairs+=1;l,r,_=headers[f][y-ay]
     lo,hi=(x+widths[f]-r,x+widths[f]-l) if flags&128 else (x+l,x+r)
     if l==255:lo=hi=0
    elif i<2 and bounds_valid>>i&1 and not (flags&2 and 32<=y-ay<60):
     cached_bound_repairs+=1;l,r,_=headers[f][y-ay]
     if l==255:lo=hi=0
     else:
      l=min(l//2,15)*2;r=widths[f]-min((widths[f]-r)//2,15)*2
      lo,hi=(x+widths[f]-r,x+widths[f]-l) if flags&128 else (x+l,x+r)
    lo=max(0,lo);hi=min(214,hi)
    if lo<hi:left,right=min(left,lo//2),max(right,(hi+1)//2)
  if dirty and (i>=current or i>=old or current_actors[i][0]!=f or current_actors[i][3]!=ay):
   cpu.mem[0x3140+i]|=2
  expected_rows.append((row,valid));expected_left.append(left);expected_right.append(right)
 for reg,val in ((24,y),(22,0x3000),(20,0x3100),(18,0x3110),(16,0x3120),(14,0x3140),(12,count),(10,buffer),(8,pad)):
  cpu.setword(reg,val) if reg in (22,20,18,16,14) else cpu.r.__setitem__(reg,val)
 saved=cpu.r[:]
 encoded_bounds=bytes(cpu.mem[sym['barbAsmRowBounds']:sym['barbAsmRowBounds']+320])
 if row_baseline:
  row_baseline.mem[:]=cpu.mem;row_baseline.r[:]=saved
  if args.baseline_bound_format=='quad':
   for i in range(old):
    if i>=2:break
    f=cpu.mem[sym['barbAsmHistory']+buffer*24+i*6+4]
    at=sym['barbAsmRowBounds']+buffer*160+i*80
    row_baseline.mem[at:at+80]=bytes(80)
    for sy,(l,r,_) in enumerate(headers[f]):
     if l!=255:row_baseline.mem[at+sy]=((l//4)<<4)|((r+3)//4)
  if args.baseline_cursors=='offset':
   for i,value in cursor_offsets.items():
    row_baseline.mem[0x3120+i*2:0x3122+i*2]=value.to_bytes(2,'little')
  row_baseline.calls=[];row_baseline.stack=[];row_baseline.cycles=0
 cpu.run(sym['BarbPrepareRows'],-1)
 assert bytes(cpu.mem[sym['barbAsmRowBounds']:sym['barbAsmRowBounds']+320])==encoded_bounds,'Preparation changed cached bounds'
 if row_baseline:
  row_baseline.run(oldsym['BarbPrepareRows'],-1)
  normalized=bytearray(cpu.mem)
  if args.baseline_cursors=='offset':
   for i,base in cursor_bases.items():
    at=0x3120+i*2;offset=int.from_bytes(normalized[at:at+2],'little')-base
    normalized[at:at+2]=offset.to_bytes(2,'little')
  if not args.baseline_packed_phase:
   for i in range(count):
    at=0x3000+i*5
    if normalized[at]<normalized[at+1]:
     data=int.from_bytes(normalized[at+2:at+4],'little');normalized[at+4]=normalized[data-2]
  if args.baseline_bound_format=='quad':
   at=sym['barbAsmRowBounds'];normalized[at:at+320]=row_baseline.mem[at:at+320]
   for i in range(count):
    before_size=max(0,row_baseline.mem[0x3110+i]-row_baseline.mem[0x3100+i])
    after_size=max(0,cpu.mem[0x3110+i]-cpu.mem[0x3100+i])
    repair_comparison['before_bytes']+=before_size;repair_comparison['after_bytes']+=after_size
    repair_comparison['narrower' if after_size<before_size else 'wider' if after_size>before_size else 'equal']+=1
   normalized[0x3100:0x3100+count]=row_baseline.mem[0x3100:0x3100+count]
   normalized[0x3110:0x3110+count]=row_baseline.mem[0x3110:0x3110+count]
  assert normalized==row_baseline.mem,('Baseline row/damage memory and equivalent cursors',case)
  assert row_baseline.r[2:18]==saved[2:18] and row_baseline.r[28:30]==saved[28:30] and row_baseline.r[1]==0
  assert not row_baseline.calls and not row_baseline.stack
  for group in ('all','same_pose' if same_pose_repairs>repairs_before else 'other'):
   m=row_metrics[group];m['cases']+=1;m['before_cycles']+=row_baseline.cycles;m['after_cycles']+=cpu.cycles
 assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0,('Row ABI',case)
 assert not cpu.calls and not cpu.stack and not cpu.refills and not cpu.reads and not cpu.writes
 assert list(cpu.mem[0x3100:0x3100+count])==expected_left,('Damage left',case,list(cpu.mem[0x3100:0x3100+count]),expected_left)
 assert list(cpu.mem[0x3110:0x3110+count])==expected_right,('Damage right',case)
 for i,(row,valid) in enumerate(expected_rows):
  got=cpu.mem[0x3000+i*5:0x3005+i*5]
  assert got[:2]==row[:2] and (not valid or got==row),('Row',case,i,got,row)
  assert int.from_bytes(cpu.mem[0x3120+i*2:0x3122+i*2],'little')==expected_cursor[i],('Cursor',case,i)
 row_cases+=1
range_cases=2400;range_rng=random.Random(0x52414e47)
for case in range(range_cases):
 cpu.mem[:]=bytes(65536);cpu.r[:]=[range_rng.randrange(256) for _ in range(32)];cpu.r[1]=0
 cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.reads=[];cpu.writes=[];cpu.refills=0
 buffer=case%2;current=case%5;old=case//5%5;first=128;last=0
 cpu.mem[sym['nextSprite']]=current;cpu.mem[sym['barbAsmCount']+buffer]=old
 for base,count in ((sym['spr'],current),(sym['barbAsmHistory']+buffer*24,old)):
  for i in range(count):
   y=range_rng.choice([-32768,-300,-128,-80,-79,-1,0,1,32,127,128,255,32767]) if case%3 else range_rng.randrange(-100,160)
   f=range_rng.randrange(len(heights));flags=range_rng.randrange(16);at=base+i*6
   cpu.mem[at:at+6]=bytes(2)+y.to_bytes(2,'little',signed=True)+bytes([f,flags])
   top,bottom=bounds[f]
   if flags&2:top,bottom=min(top,32),max(bottom,60)
   first=min(first,max(0,y+top));last=max(last,min(128,y+bottom))
 cpu.r[24]=buffer;saved=cpu.r[:];cpu.run(sym['BarbRowRange'],-1)
 assert cpu.word(24)==first+(last<<8),('Row range',case,cpu.word(24),first,last)
 assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0
 assert not cpu.calls and not cpu.stack and not cpu.refills and not cpu.reads and not cpu.writes

assert same_pose_repairs>=100,same_pose_repairs
blood_row_cases=2400;blood_rng=random.Random(0x424c4f44)
for case in range(blood_row_cases):
 cpu.mem[:]=bytes(65536);cpu.r[:]=[blood_rng.randrange(256) for _ in range(32)];cpu.r[1]=0
 cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.reads=[];cpu.writes=[];cpu.refills=0
 y=case%128;buffer=case%2;left=107;right=0
 for address in (sym['barbAsmBloodCurrent'],sym['barbAsmBloodBounds']+buffer*4):
  lo=blood_rng.randrange(108);hi=blood_rng.randrange(lo,108)
  top=blood_rng.randrange(129);bottom=blood_rng.randrange(top,129)
  cpu.mem[address:address+4]=bytes([lo,hi,top,bottom])
  if top<=y<bottom:left=min(left,lo);right=max(right,hi)
 cpu.r[24]=y;cpu.r[22]=buffer;saved=cpu.r[:];cpu.run(sym['BarbBloodRow'],-1)
 assert cpu.word(24)==left+(right<<8),('Blood bounds',case,cpu.word(24),left,right)
 assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0
 assert not cpu.calls and not cpu.stack and not cpu.refills and not cpu.reads and not cpu.writes
pair_build_cases=2400;pair_rng=random.Random(0x50414c53);pair_max=0;pair_cycles=0
# Compile the retained C algorithm as a standalone leaf for a bounded CPU
# comparison. This is not the cycle cost of its old inlined firmware site.
pair_reference=R/'build/asm-pair-reference';pair_reference.mkdir(exist_ok=True)
pair_source=re.search(r'static void BarbBuildPairs\(.*?\n}\n',(R/'platform/compositor.inc').read_text(),re.S)[0]
pair_source=pair_source.replace('static void BarbBuildPairs','void CBuildPairs')
pair_c=pair_reference/'reference.c';pair_c.write_text('#include <stdint.h>\ntypedef uint8_t u8;typedef uint16_t u16;\n#define BARB_SPRITE_FLIP_X 128\n'+pair_source)
pair_elf=pair_reference/'reference.elf'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-nostartfiles','-Wl,-e,CBuildPairs',str(pair_c),'-o',str(pair_elf)],check=True)
for command,suffix in ((['avr-nm','-n'],'.sym'),(['avr-objdump','-d','-z'],'.lss')):
 (pair_reference/('reference'+suffix)).write_text(subprocess.check_output(command+[str(pair_elf)],text=True))
pair_symbols={v[-1]:int(v[0],16) for line in (pair_reference/'reference.sym').read_text().splitlines() if len(v:=line.split())==3}
saved_artifact=avr.artifact;avr.artifact=lambda profile,suffix:pair_reference/('reference'+suffix)
pair_c_cpu=avr.AVR('reference');avr.artifact=saved_artifact
pair_c_max=0;pair_c_cycles=0
for case in range(pair_build_cases):
 cpu.mem[:]=bytes(65536);cpu.r[:]=[pair_rng.randrange(256) for _ in range(32)];cpu.r[1]=0
 cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.reads=[];cpu.writes=[];cpu.refills=0
 palette=[pair_rng.randrange(16) for _ in range(4)];flags=case&255
 source=0x30fe;dest=0x31f3
 cpu.mem[source:source+4]=bytes(palette);cpu.mem[dest-1:dest+33]=bytes([165])*34
 expected=bytearray()
 for code in range(16):
  a,b=divmod(code,4)
  if flags&128:a,b=b,a
  expected.extend([(palette[a]<<4)|palette[b],(0 if a else 240)|(0 if b else 15)])
 cpu.setword(24,dest);cpu.setword(22,source);cpu.r[20]=flags;saved=cpu.r[:]
 cpu.run(sym['BarbBuildPairs'],-1)
 assert cpu.mem[dest:dest+32]==expected,('Pair table',case,palette,flags)
 assert cpu.mem[dest-1]==cpu.mem[dest+32]==165 and cpu.mem[source:source+4]==bytes(palette)
 assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0,('Pair table ABI',case)
 assert not cpu.calls and not cpu.stack and not cpu.refills and not cpu.reads and not cpu.writes
 pair_max=max(pair_max,cpu.cycles);pair_cycles+=cpu.cycles
 pair_c_cpu.mem[:]=cpu.mem;pair_c_cpu.r[:]=saved;pair_c_cpu.stack=[];pair_c_cpu.calls=[];pair_c_cpu.cycles=0
 pair_c_cpu.mem[dest:dest+32]=bytes(32)
 pair_c_cpu.run(pair_symbols['CBuildPairs'],-1)
 assert pair_c_cpu.mem[dest:dest+32]==expected
 pair_c_max=max(pair_c_max,pair_c_cpu.cycles);pair_c_cycles+=pair_c_cpu.cycles
assert all(span_pixel_paths.values()),span_pixel_paths
report=dict(passed=True,cases=cases,span_pixel_paths=span_pixel_paths,all_poses=True,actors_up_to=4,clipped_signed_world_positions=True,
 foreground_oracle='Original GIF alpha',both_facings=True,blade_levels=4,abi_preserved=True,
 interrupts_unchanged=True,interior_mask_read_elision=True,empty_blade_fast_path=True,
 row_preparation_cases=row_cases,row_range_cases=range_cases,same_pose_row_repairs=same_pose_repairs,blood_row_cases=blood_row_cases,separate_blood_bounds=True,maximum_cpu_cycles=maximum,mean_cpu_cycles=cycles/cases,
 cached_bound_repairs=cached_bound_repairs,all_bound_validity_masks=True,
 pair_build_cases=pair_build_cases,pair_build_max_cycles=pair_max,pair_build_mean_cycles=pair_cycles/pair_build_cases,
 pair_build_c_reference_max_cycles=pair_c_max,pair_build_c_reference_mean_cycles=pair_c_cycles/pair_build_cases,
 rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest())
if row_baseline:
 report.update(row_kernel_cycles=row_metrics,span_kernel_cycles=span_metrics,span_exact_baseline_memory=True,span_exact_baseline_transactions=True,baseline_sha256=hashlib.sha256(avr.rom_path(args.baseline_dir).read_bytes()).hexdigest(),row_exact_baseline_pixels_and_damage=args.baseline_bound_format=='margin2',row_exact_baseline_descriptors_and_cursors=True,row_cursors_equivalent=True,repair_comparison=repair_comparison)
(R/'build/asm-compositor-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
