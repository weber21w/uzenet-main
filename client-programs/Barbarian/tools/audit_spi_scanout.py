"""Audit linked scanout with a strict 17-clock SPI device and UART branches."""
from pathlib import Path
import argparse,hashlib,json,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
parser=argparse.ArgumentParser();parser.add_argument('--rom-dir',type=Path,default=R/'default')
parser.add_argument('--output',type=Path,default=R/'build/spi-17-scanout-audit.json')
args=parser.parse_args()
import sfa_avr_model as avr
BASE=R/'build/hsync-before'
SPI=bytes((i*71+(i>>8)*19)&255 for i in range(131072))
PALETTE=bytes(i*13 for i in range(16))
class Video(avr.AVR):
 def complete(self):
  if self.pending is not None and self.cycles>=self.pending[0]:
   self.received=self.pending[1];self.pending=None
 def io_read(self,port):
  assert port==46
  self.complete()
  if self.strict:
   assert self.pending is None,('Early SPI read',self.case,self.cycles,self.pending)
   self.read_gaps.append(self.cycles-self.last_out)
  return self.received
 def io_write(self,port,value):
  if port==8:self.pixels.append((self.cycles,value));return
  if port==22:return
  assert port==46
  self.complete()
  assert self.pending is None,('SPI write collision',self.case,self.cycles,self.pending)
  if self.selected_out is not None:
   gap=self.cycles-self.selected_out
   if self.strict:assert gap>=18,('OUT cadence shorter than working stock path',self.case,hex(self.pc),gap)
   self.write_gaps.append(gap)
  self.selected_out=self.last_out=self.cycles;self.stream.append(value)
  if self.command_bytes<4:
   if not self.command_bytes:assert value==3
   else:self.address=(self.address<<8)|value
   self.command_bytes+=1
   if self.command_bytes==4:self.addresses.append(self.address)
   incoming=255
  else:incoming=SPI[self.address];self.address+=1
  self.pending=(self.cycles+(17 if self.strict else 16),incoming)
 def io_bit(self,port,bit,value):
  if (port,bit)==(1,7):return # UART flow control only.
  assert (port,bit)==(2,4)
  if not value:
   self.command_bytes=self.address=0;self.selected_out=None
  else:
   self.complete();assert self.pending is None,('CS released early',self.case)
 def before_step(self):
  assert self.code[self.pc][1] not in ('cli','sei')
  if self.pc==self.sym['walk_line'] and 'un_uart' in self.sym:
   status,head,tail,threshold,tx=self.case
   self.mem[0xc0]=status;self.mem[0xc6]=0x65
   base=self.sym['un_uart']
   for offset,value in ((42,head),(43,tail),(37,threshold),(44,tx),(45,0),(78,0x5a)):
    self.mem[base+offset]=value
  if self.pc==self.sym['hsync_pulse']:
   self.hsyncs.append(self.cycles);self.r[30]=0xa7
   self.pc=self.calls.pop();self.cycles+=self.hsync_cycles
  return False
def load(folder,strict):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Video('three');cpu.sym=avr.symbols('three');cpu.strict=strict
 cpu.rom=avr.rom_path(folder) if (folder/'BARBARIN.UZE').exists() else folder/'BARBDIAG.UZE'
 cpu.flash[:61440]=cpu.rom.read_bytes()[512:61952]
 # Execute the real linked routine, including RET. The earlier fixed 240
 # clock stub omitted the kernel wrapper; the actual routine takes 258.
 durations=set()
 for phase in range(4):
  h=avr.AVR('three');h.flash[:]=cpu.flash
  h.io_read=lambda port:h.mem[32+port]
  h.io_write=lambda port,value:h.mem.__setitem__(32+port,value)
  h.mem[32+0x2b]=phase;h.run(cpu.sym['hsync_pulse'],-1);durations.add(h.cycles+4)
 assert durations=={258},durations
 cpu.hsync_cycles=durations.pop()
 return cpu
old=load(BASE,False);new=load(args.rom_dir.resolve(),True)
def run(c,front,camera,traffic):
 c.r[:]=[0]*32;c.mem[:]=bytes(65536);c.calls=[];c.stack=[];c.cycles=0
 c.case=traffic;c.addresses=[];c.pixels=[];c.hsyncs=[];c.stream=[];c.read_gaps=[];c.write_gaps=[]
 c.pending=None;c.received=255;c.selected_out=None;c.last_out=0;c.command_bytes=c.address=0
 for name,value in (('walk_ready',1),('render_lines_count',128)):
  c.mem[c.sym[name]]=value
 c.mem[c.sym['walk_palette']:c.sym['walk_palette']+16]=PALETTE
 c.mem[c.sym['barbScanBase']:c.sym['barbScanBase']+2]=(front+13).to_bytes(2,'little')
 c.mem[c.sym['barbScanCamera']]=camera
 c.run(c.sym['walk_video'],-1)
 expected=[front+y*107+(13 if y<3 else camera) for y in range(128)]
 assert c.addresses==expected and len(c.pixels)==128*161
 for y,address in enumerate(expected):
  expected_pixels=[PALETTE[n] for b in SPI[address:address+80] for n in (b>>4,b&15)]+[0]
  assert [v for _,v in c.pixels[y*161:(y+1)*161]]==expected_pixels,('Pixels',front,camera,traffic,y)
 assert not c.calls and not c.stack and c.r[1]==0
 return c.pixels[:],c.hsyncs[:],c.cycles,c.stream[:]
traffic=[(0,0,0,1,0),(32,0,0,1,0),(160,0,0,1,1),(160,0,0,31,1),
 (160,31,0,1,1),(180,0,0,1,1)]
if 'un_uart' not in new.sym:traffic=traffic[:1]
cases=0;reads=[];writes=[]
for t in traffic:
 for front in (0,13696):
  for camera in (0,13,27):
   before=run(old,front,camera,t);after=run(new,front,camera,t)
   bp,bh,bc,bs=before;ap,ah,ac,astream=after
   assert [(clock+10,value) for clock,value in ap]==bp,('Pixel data/phase',front,camera,t)
   assert [clock+10 for clock in ah[:-1]]==bh[:-1],('Active HSYNC phase',front,camera,t)
   assert ah[-1]+6==bh[-1] and ac+6==bc,('Exit HSYNC phase',front,camera,t)
   assert bs==astream,('SPI payload',front,camera,t)
   assert {b-a for a,b in zip(ah,ah[1:])}=={1820},('Line periods',front,camera,t)
   reads.extend(new.read_gaps);writes.extend(new.write_gaps);cases+=1
assert min(reads)>=17 and min(writes)>=18
report=dict(passed=True,cases=cases,rows=cases*128,viewport_pixels=cases*128*160,
 minimum_out_to_in_clocks=min(reads),minimum_out_to_out_clocks=min(writes),
 all_header_bytes_timed=True,read_before_next_write=True,real_hsync_routine_clocks=258,
 line_period_clocks=1820,entry_advance_clocks=10,exit_wait_added_clocks=4,
 pixel_values_unchanged=True,raster_relative_dac_unchanged=True,
 exact_spi_payload=True,uart_variants=traffic,both_buffers=True,camera_anchors=[0,13,27],
 physical_hardware_tested=False,rom_sha256=hashlib.sha256(new.rom.read_bytes()).hexdigest(),
 baseline_sha256=hashlib.sha256((BASE/'BARBARIN.UZE').read_bytes()).hexdigest())
args.output.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
