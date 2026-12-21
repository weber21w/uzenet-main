"""Execute linked compositor instructions: SPI timing, ABI, guard and pixels."""
import argparse,hashlib,json,random,struct,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--build',type=Path,default=R/'build/audio-fifo')
O=parser.parse_args().build.resolve()
sys.path.insert(0,str(R.parent/'SpiRamTiles/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:O/('SFA2-walk'+suffix)
sym={p[-1]:int(p[0],16)&65535 for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
class CPU(avr.AVR):
 def __init__(self):
  super().__init__('probe');self.flash[:len(rom)]=rom;self.ram=bytearray(4*1024*1024)
  self.last_out=None;self.selected=False;self.phase=0;self.ready=0;self.received=0;self.address=0;self.release_at=None;self.transfers=0
 def io_bit(self,port,bit,value):
  if (port,bit)==(2,4):
   assert self.cycles>=self.ready,('CS before transfer complete',self.cycles,self.ready)
   if value:self.transactions.append((self.command,self.transaction_start,self.phase-4))
   self.selected=not value;self.phase=0;self.address=0;self.last_out=None
 def io_write(self,port,value):
  if port!=0x2e:self.mem[port+32]=value;return
  assert self.selected and self.cycles>=self.ready,('SPI collision',self.cycles,self.ready)
  if self.last_out is not None:assert self.cycles-self.last_out>=18,('SPI OUT spacing',hex(self.pc),self.cycles-self.last_out)
  self.last_out=self.cycles
  if self.phase==0:assert value in (2,3);self.command=value
  elif self.phase<4:
   self.address=(self.address<<8)|value
   if self.phase==3:self.transaction_start=self.address
  else:
   assert 0<=self.address<len(self.ram)
   if self.command==2:self.ram[self.address]=value
   else:self.received=self.ram[self.address]
   self.address+=1;self.transfers+=1
  self.phase+=1;self.ready=self.cycles+17
 def io_read(self,port):
  if port!=0x2e:return self.mem[port+32]
  assert self.cycles>=self.ready,('early SPI read',self.cycles,self.ready)
  return self.received
 def before_step(self):
  if self.release_at is not None and self.cycles>=self.release_at:self.mem[sym['sync_phase']]=0
 def reset(self):
  assert not self.selected and not self.stack and not self.calls
  self.cycles=self.ready=0;self.outputs=[];self.transactions=[];self.r=[(r*17+9)&255 for r in range(32)];self.r[1]=0
  self.c=self.z=self.s=0;self.release_at=None
 def set(self,name,data):
  if isinstance(data,int):data=bytes([data])
  self.mem[sym[name]:sym[name]+len(data)]=data
 def abi(self):
  assert all(self.r[r]==(r*17+9)&255 for r in list(range(2,18))+[28,29])
  assert self.r[1]==0 and not self.stack and not self.calls and not self.selected
rom=(O/'SFA2-walk.bin').read_bytes();cpu=CPU();guards=0
# Every pulse, all byte-count margin transitions, and every production height.
for start,height in ((132,1),(100,64),(73,118),(80,110)):
 for count in (1,63,64,127,128,191,192,200):
  for pulse in range(256):
   for ready,phase in ((0,1),(1,0),(1,1)):
    cpu.reset();cpu.set('first_render_line',start);cpu.set('render_lines_count',height);cpu.set('walk_ready',ready);cpu.set('sync_phase',phase);cpu.set('sync_pulse',pulse);cpu.set('audio_bus_waits',b'\0\0')
    cpu.r[18]=count;args=cpu.r[18:25];cpu.release_at=200
    cpu.run(sym['GraphicsBusWait'],-1);cpu.abi()
    blocked=ready and phase and 252-start-height<=pulse<=254-start+(count>>6)
    assert (cpu.cycles>=200)==bool(blocked),(height,count,pulse,ready,phase,cpu.cycles)
    assert cpu.mem[sym['audio_bus_waits']]==bool(blocked)
    assert cpu.r[18]==args[0] and cpu.r[20:25]==args[2:]
    guards+=1
rng=random.Random(9461)
def seed(address,length):cpu.ram[address:address+length]=rng.randbytes(length)
background=0x1fff0;actor_bases=(0x2fff0,0x20fff0);shot_bases=(0x300000,0x310000)
banner_base=int(__import__('re').search(r'BANNER_OFFSET (\d+)',(O/'frontend_assets.h').read_text())[1])
seed(background,26000)
for address in actor_bases:seed(address,16384)
for address in shot_bases:seed(address,1536)
seed(banner_base,18*1152)
from export_sparks import generate as generate_sparks, combo_pixels, SPARK_SLOT
spark_pixels=generate_sparks(json.loads((O/'assets.json').read_text())['palettes'])
cpu.ram[SPARK_SLOT:SPARK_SLOT+len(spark_pixels)]=spark_pixels
combo=combo_pixels();cpu.ram[SPARK_SLOT+1152:SPARK_SLOT+1152+len(combo)]=combo
cpu.set('scene_background',background.to_bytes(4,'little'));cpu.set('back',62)
cpu.set('walk_ready',1);cpu.set('render_lines_count',118)
pixels=0;span_cases=1200
for case in range(span_cases):
 cpu.reset();cpu.set('sync_phase',0)
 banner_y=rng.choice((18,52,90));cpu.set('banner_y',banner_y)
 y=rng.randrange(16,128) if case<600 else banner_y+(case%24)
 camera=rng.randrange(0,121)*2;shift=rng.randrange(-min(20,camera),min(20,240-camera)+1,2)
 first=rng.randrange(200);last=rng.randrange(first+1,201)
 if case>=900:
  n=(1,2,7,8,9,10,11,16,32,200)[case%10]
  first=rng.randrange(201-n);last=first+n
 if case<160:y=20+case%5
 counts=bytes((case%32,(case//4)%32));cpu.set('hud_combo',counts)
 cpu.set('line',y);cpu.set('camera',camera);cpu.set('row_shift',struct.pack('<h',shift))
 priority=rng.randrange(2);cpu.set('walk_first_actor',priority)
 actors=[];rects=[];edges=[];flips=[]
 for i in (0,1):
  w=rng.randrange(1,65)*2;h=rng.randrange(1,129);top=rng.randrange(-128,128)
  origin=rng.randrange(max(0,-shift)//2,(400-w-max(0,shift))//2+1)*2
  if case>=900 and i==priority:
   w=h=128;top=y-case%128
   origin=min(max(0,-shift,first*2-20),400-w-max(0,shift))&~1
  flip=rng.randrange(2);flips.append(flip)
  actors.append((actor_bases[i],w,h,0,top));rects.append((origin,top,w,h))
  edge=sorted([rng.randrange(w//2+1)*2 for _ in range(2)])
  if case>=900 and i==priority:edge=[0,w] if case%3 else [w,w]
  edges.append(edge)
  cpu.mem[sym['bounds']+1024+i*256:sym['bounds']+1280+i*256]=bytes(edge)*128
 cpu.set('actors',b''.join(struct.pack('<IBBBb',*a) for a in actors));cpu.set('current',b''.join(struct.pack('<HbBB',*r) for r in rects));cpu.set('walk_vertical_flip',bytes(flips))
 effects=[]
 for i in range(4):
  x=rng.randrange(max(0,-shift)//2,(376-max(0,shift))//2+1)*2;skip=rng.randrange(12)*2;width=rng.randrange((24-skip)//2+1)*2;face=rng.randrange(8);top=rng.randrange(-15,128)
  if case%12==0:
   x=min(188,first)*2-shift
   width,skip,top=24,0,y-7
   if i>=2:face=8+3*(i-2)+case//12%3
  elif i>=2:
   x=max(0,min(188,first-case%3))*2-shift
   width,skip,face,top=24,0,8+3*(i-2)+case//4%3,y-(case//12+i)%18
  effects.append((x,width,skip,face,top))
  if i<2:
   addr=sym['walk_cache']+212+i*18;cpu.mem[addr:addr+4]=shot_bases[i].to_bytes(4,'little')
 cpu.set('effects',b''.join(struct.pack('<hBBBb',*e) for e in effects))
 banner=rng.randrange(19);slide=rng.randrange(9)*16;cpu.set('banner',banner);cpu.set('banner_slide',slide)
 offset=y*200+first;expected=bytearray(cpu.ram[background+offset:background+offset+last-first])
 def blend(address,left,right):
  for j,v in enumerate(cpu.ram[address:address+right-left],left-first):expected[j]=((v&240) or (expected[j]&240))|((v&15) or (expected[j]&15))
 for i in (priority,priority^1):
  base,w,h,_,top=actors[i];dy=y-top;origin=(rects[i][0]+shift)//2
  if not 0<=dy<h:continue
  left=max(first,origin+edges[i][0]//2);right=min(last,origin+edges[i][1]//2)
  if right>left:blend(base+(h-1-dy if flips[i] else dy)*(w//2)+left-origin,left,right)
 for i,(x,w,skip,face,top) in enumerate(effects):
  if not w or not top<=y<top+16:continue
  origin=(x+shift)//2;left=max(first,origin);right=min(last,origin+w//2)
  base=SPARK_SLOT if face&8 else shot_bases[i]
  if right>left:blend(base+(face&7)*192+(y-top)*12+left-origin+skip//2,left,right)
 if banner and banner_y<=y<banner_y+24:
  # Banners are clipped to the visible viewport even when a dirty span extends
  # outside it to erase an older scrolled image.
  viewport=(camera+shift)//2
  x=(camera+shift+32+(slide if y&1 else -slide))//2;left=max(first,x,viewport);right=min(last,x+48,viewport+80)
  if right>left:blend(banner_base+(banner-1)*1152+(y-banner_y)*48+left-x,left,right)
 if 20<=y<25:
  for side,count in enumerate(counts):
   if not count:continue
   origin=(camera+shift)//2+(72 if side else 4)
   left=max(first,origin);right=min(last,origin+4)
   if right>left:blend(SPARK_SLOT+1152+count*20+(y-20)*4+left-origin,left,right)
 start=62*65536+offset;cpu.ram[start-1:start+len(expected)+1]=bytes([165])*(len(expected)+2)
 scratch=bytes(cpu.mem[sym['walk_cache']+200:sym['walk_cache']+256])
 cpu.r[24]=first;cpu.r[22]=last
 if 'SpanCore' in sym:
  cpu.r[5]=y;cpu.setword(8,shift);cpu.run(sym['SpanCore'],-1)
  assert cpu.r[5]==y and cpu.word(8)==shift&65535
  assert cpu.r[1]==0 and not cpu.stack and not cpu.calls and not cpu.selected
 else:cpu.run(sym['Span'],-1);cpu.abi()
 assert cpu.ram[start:start+len(expected)]==expected,('span pixels',case,y,first,last,banner,slide)
 assert cpu.ram[start-1]==cpu.ram[start+len(expected)]==165
 assert bytes(cpu.mem[sym['walk_cache']+200:sym['walk_cache']+256])==scratch
 assert cpu.mem[sym['walk_busy']]==0
 assert cpu.transactions[0]==(3,background+offset,last-first),('background transfer count',case,cpu.transactions[0])
 assert cpu.transactions[-1]==(2,start,last-first),('framebuffer transfer count',case,cpu.transactions[-1])
 pixels+=len(expected)*2
class RowCPU(CPU):
 def before_step(self):
  if self.pc==sym.get('SpanCore',sym.get('Span')):
   self.spans.append((self.r[24],self.r[22]));self.mock_return()
   if 'SpanCore' in sym:
    for r in (*range(2,5),6,7,*range(10,18),28,29):self.r[r]=rng.randrange(256)
  elif self.pc==sym['RowCamera']:
   result=scroll(self.r[24],self.r[22],self.mem[sym['super_bg']]);self.mock_return();self.r[24]=result
 def mock_return(self):
  self.pc=self.calls.pop();self.cycles+=4
  # A C call can destroy every caller-saved register and arithmetic flag.
  for r in [0,*range(18,28),30,31]:self.r[r]=rng.randrange(256)
  self.c=self.z=self.s=1
def scroll(cam,y,bg):
 if bg>=2:return cam
 rate=list(map(int,__import__('re').search(r'WALK_SCROLL_RATES {(.*)}',(O/'stage_scroll.h').read_text())[1].split(',')))[y];v=(cam-120)*rate
 return 120+(1 if v>=0 else -1)*((abs(v)+128)//256)*2
cpu=RowCPU();row_spans=0;row_cases=5000;merged=0;separate=0;repaints=0
for case in range(row_cases):
 cpu.reset();cpu.spans=[]
 banner_y=rng.choice((18,52,90));cpu.set('banner_y',banner_y)
 y=rng.randrange(129);top=rng.randrange(16,129);bottom=rng.randrange(16,129)
 if case%3:top=16;bottom=128
 bank=rng.randrange(2);cam=rng.randrange(121)*2;oldcam=rng.randrange(121)*2
 bg=rng.choice([0,0,0,1,2,14,254]);oldbg=bg if case%5 else (bg+1)%255;part=rng.randrange(2)
 cpu.set('line',y);cpu.set('dirty_top',top);cpu.set('dirty_bottom',bottom);cpu.set('back',61+bank)
 cpu.set('camera',cam);cpu.set('history_camera',bytes([oldcam])*2);cpu.set('super_bg',bg);cpu.set('history_bg',bytes([oldbg])*2);cpu.set('repaint_part',part)
 cpu.set('base_scroll',scroll(cam,16,bg));cpu.set('old_base_scroll',scroll(oldcam,16,bg));cpu.set('row_shift',struct.pack('<h',-311))
 yy=max(y,top);shift=scroll(cam,min(yy,127),bg)-cam;oldshift=scroll(oldcam,min(yy,127),bg)-oldcam
 rects=[];edges=[];fx=[]
 for group,camera in enumerate((oldcam,oldcam,cam)):
  for slot in range(2):
   w=rng.randrange(65)*2;h=rng.randrange(129);pose_y=rng.randrange(-128,128)
   if case%4 and yy<128:pose_y=max(-128,yy-rng.randrange(129))
   x=camera+rng.randrange((160-w)//2+1)*2
   rect=(x,pose_y,w,h);edge=sorted(rng.randrange(w//2+1)*2 for _ in range(2))
   rects.append(rect);edges.append(edge)
   address=sym['bounds']+group*512+slot*256;cpu.mem[address:address+256]=bytes(edge)*128
   width=rng.randrange(13)*2;pose_y=rng.randrange(-128,128)
   if case%3 and yy<128:pose_y=yy-rng.randrange(20)
   fx.append((camera+rng.randrange((160-width)//2+1)*2,width,0,0,pose_y))
 cpu.set('current',b''.join(struct.pack('<HbBB',*r) for r in rects[4:]));cpu.set('history',b''.join(struct.pack('<HbBB',*r) for r in rects[:4]))
 fx=[fx[i:i+2]+[(x,w,skip,8,max(-128,y-2)) for x,w,skip,_,y in fx[i:i+2]] for i in (0,2,4)]
 cpu.set('effects',b''.join(struct.pack('<hBBBb',*e) for e in fx[2]))
 cpu.set('effect_history',b''.join(struct.pack('<hBBBb',*e) for group in fx[:2] for e in group))
 dirty=[rng.randrange(2) for _ in range(4)];cpu.set('dirty_actor',bytes(dirty[:2]));cpu.set('dirty_effect',bytes(dirty[2:]))
 banner=rng.randrange(6);oldbanner=banner if case%3 else rng.randrange(6);slide=rng.randrange(9)*16;oldslide=slide if case%4 else rng.randrange(9)*16
 cpu.set('banner',banner);cpu.set('banner_slide',slide);cpu.set('history_banner',bytes([oldbanner])*2);cpu.set('history_slide',bytes([oldslide])*2)
 banner_dirty=banner!=oldbanner or slide!=oldslide or bool(oldbanner and cam!=oldcam)
 cpu.set('banner_dirty',int(banner_dirty))
 expected=[];final_part=part;final_line=yy+1;final_shift=shift
 if yy>=bottom:final_line=128;final_shift=-311
 elif oldbg!=bg:
  if bg>=2:expected=[(60,140)]
  else:expected=[(part*100,part*100+100)];final_part=1-part;final_line=yy+(part==1)
  repaints+=1
 else:
  intervals=[]
  for slot in range(2):
   lo,hi=200,0
   for group,s in ((2,shift),(bank,oldshift)):
    index=group*2+slot;x,pose_y,w,h=rects[index];dy=(yy-pose_y)&255
    if dirty[slot] and (group==2 or w) and dy<h and edges[index][0]!=edges[index][1]:
     origin=(x+s)//2;lo=min(lo,origin+edges[index][0]//2);hi=max(hi,origin+edges[index][1]//2)
    for x,w,_,_,pose_y in (fx[group][slot],fx[group][slot+2]):
     if dirty[slot+2] and w and 0<=(yy-pose_y)&255<16:
      origin=(x+s)//2;lo=min(lo,origin);hi=max(hi,origin+w//2)
   intervals.append([lo,hi])
  if 20<=yy<25:
   origin=(cam+shift)//2;oldorigin=(oldcam+oldshift)//2
   intervals[0][0]=min(intervals[0][0],origin,oldorigin);intervals[0][1]=max(intervals[0][1],origin+80,oldorigin+80)
  if banner_y<=yy<banner_y+24 and banner_dirty:
   origin=(cam+shift)//2;oldorigin=(oldcam+oldshift)//2
   intervals[0][0]=min(intervals[0][0],origin,oldorigin);intervals[0][1]=max(intervals[0][1],origin+80,oldorigin+80)
  (l0,h0),(l1,h1)=intervals
  if h0>l0 and h1>l1 and l0<=h1+4 and l1<=h0+4:expected=[(min(l0,l1),max(h0,h1))];merged+=1
  else:expected=[(l,h) for l,h in intervals if h>l];separate+=len(expected)==2
 cpu.run(sym['Row'],-1);cpu.abi()
 assert cpu.spans==expected,('Row spans',case,yy,cpu.spans,expected)
 assert cpu.mem[sym['line']]==final_line and cpu.mem[sym['repaint_part']]==final_part,('Row advance',case)
 assert struct.unpack_from('<h',cpu.mem,sym['row_shift'])[0]==final_shift,('Row shift',case)
 row_spans+=len(expected)
assert min(merged,separate,repaints)>100,(merged,separate,repaints)
batch_cases=0
if 'Rows' in sym:
 def batch_setup(c,height,pulse,phase,start=73):
  c.reset();c.spans=[]
  c.set('first_render_line',start)
  for n,v in [('line',120),('dirty_top',16),('dirty_bottom',128),('back',61),('camera',120),('super_bg',0),('repaint_part',0),('base_scroll',120),('sync_phase',phase),('sync_pulse',pulse),('render_lines_count',height)]:c.set(n,v)
  c.set('history_bg',b'\1\1')
 for start,height in ((132,1),(100,64),(73,118),(80,110)):
  for pulse in range(256):
   for phase in (0,1):
    batch_setup(cpu,height,pulse,phase,start)
    allowed=not phase or pulse<=252-start-height or pulse>=260-start
    cpu.run(sym['Rows'],-1);cpu.abi()
    assert cpu.spans==([(0,100),(100,200)]*8 if allowed else []),(height,pulse,phase)
    assert cpu.mem[sym['line']]==(128 if allowed else 120)
    batch_cases+=1
 class BoundaryCPU(RowCPU):
  def before_step(self):
   if self.pc==sym['RowCore']:
    self.core_visits+=1
    if self.core_visits==3:self.set('sync_phase',1);self.set('sync_pulse',186)
   return super().before_step()
 boundary=BoundaryCPU();batch_setup(boundary,118,0,0);boundary.core_visits=0
 boundary.run(sym['Rows'],-1);boundary.abi()
 assert boundary.spans==[(0,100),(100,200),(0,100)] and boundary.mem[sym['line']]==121
 assert boundary.mem[sym['repaint_part']]==1
 batch_cases+=1
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),guard_cases=guards,span_cases=span_cases,pixels_compared=pixels,row_cases=row_cases,row_spans=row_spans,merged=merged,separate=separate,repaints=repaints,spi_timing=True,abi_preserved=True,negative_origins=True,vertical_flip=True,clipped_banners=True,bank_carries=True,background_transfer_counts=True,pipeline_threshold_cases=300,batch_cases=batch_cases)
(O/'asm-compositor-checks.json').write_text(json.dumps(report,indent=2));print(report)
