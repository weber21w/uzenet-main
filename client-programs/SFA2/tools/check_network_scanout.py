"""Execute linked video/UART instructions against the preserved offline raster."""
import json,hashlib,random,os
from pathlib import Path
import audio_avr_model as avr
R=Path(__file__).resolve().parents[1];O=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/audio-fifo'));B=R/'build/network-client-baseline'
CACHE={}
def syms(path):
    return {p[-1]:int(p[0],16)&65535 for l in (path/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
class CPU(avr.AVR):
    def __init__(self,path,head=0,tail=0,status=0x20,th=0,tt=0):
        avr.artifact=lambda p,s:path/('SFA2-walk'+s)
        if path not in CACHE:
            super().__init__('probe');self.sym=syms(path)
            code=(path/'SFA2-walk.bin').read_bytes();self.flash[:len(code)]=code
            self.ram=bytes((i*19+0x7e)&255 for i in range(40000))
            CACHE[path]=(self.code,self.sym,self.flash,self.ram)
        self.code,self.sym,self.flash,self.ram=CACHE[path]
        self.r=[0]*32;self.mem=bytearray(65536)
        self.pc=self.cycles=self.c=self.z=self.t=self.s=0
        self.stack=[];self.calls=[];self.outputs=[];self.syncs=[];self.sync_rises=[]
        self.strict=path==O;self.last_out=None;self.received_source=None;self.selected=False;self.phase=0;self.ready=0;self.received=0;self.pending=0;self.addr=0;self.transfers=0;self.sent=[]
        self.mem[0xc0]=status;self.mem[0xc6]=0x7d;self.mem[0xc1]=0x18
        self.mem[0x21]=0x80;self.mem[0x22]=0
        self.mem[self.sym['walk_palette']:self.sym['walk_palette']+16]=bytes(i*13 for i in range(16))
        self.setword(26,0x180);self.mem[0x180:0x183]=bytes([0,0x10,0])
        self.r[3]=0;self.r[7]=0x10;self.r[6]=0;self.r[8]=2
        self.r[16]=3;self.r[23]=7;self.setword(24,self.sym["walk_kernel_0"]//2)
        if 'un_uart' in self.sym:
            base=self.sym['un_uart'];self.mem[base+34:base+38]=bytes([6,1,13,15])
            self.mem[base+42:base+46]=bytes([head,tail,th,tt])
            self.mem[base+78:base+86]=bytes(range(0xa0,0xa8))
    def before_step(self):
        if self.pc==self.sym['hsync_pulse']:
            # Same kernel/mixer ABI and cost in both ROMs; mixer itself has
            # separate exhaustive tests. Scramble Z, as the real mixer does.
            self.syncs.append(self.cycles)
            self.cycles+=250;self.setword(30,0x1234);self.r[1]=0
            self.pc=self.calls.pop()
        _,op,arg,_=self.code[self.pc]
        if op=='lds' and arg.split(',')[-1].strip().lower()=='0x00c6':
            self.mem[0xc0]&=~0x80
        if op=='sts' and arg.split(',')[0].strip().lower()=='0x00c6':
            self.sent.append(self.r[int(arg.split(',')[1].strip()[1:])])
    def io_bit(self,port,bit,value):
        if (port,bit)==(2,4):
            assert self.cycles>=self.ready,('SPI CS before completion',self.cycles,self.ready)
            self.selected=not value;self.phase=self.addr=0;self.last_out=None
    def io_write(self,port,value):
        if port!=0x2e:self.mem[32+port]=value;return
        assert self.selected and self.cycles>=self.ready,('SPI collision',self.cycles,self.ready)
        if self.strict and self.last_out is not None:assert self.cycles-self.last_out>=18,('SPI OUT spacing',hex(self.pc),self.cycles-self.last_out)
        self.received_source=self.last_out
        self.last_out=self.cycles
        self.received=self.pending
        if self.phase==0:assert value==3
        elif self.phase<4:self.addr=(self.addr<<8)|value
        else:self.pending=self.ram[self.addr];self.addr+=1;self.transfers+=1
        self.phase+=1;self.ready=self.cycles+(17 if self.strict else 16)
    def io_read(self,port):
        if port!=0x2e:return self.mem[32+port]
        # AVR SPDR has a separate receive buffer. Reading after starting the
        # next transfer returns the previously completed byte, not its TX latch.
        if self.cycles>=self.ready:self.received=self.pending;self.received_source=self.last_out
        if self.strict:assert self.received_source is not None and self.cycles-self.received_source>=17,("SPI IN latency",hex(self.pc),self.cycles,self.received_source)
        return self.received
    def pixels(self):return [(c,v) for c,p,v in self.outputs if p==8]
    def line(self):
        self.run(self.sym['walk_line'],self.sym['walk_end'])
        return self.pixels()
reference=CPU(B).line()
assert len(reference)==160 and all(reference[i+1][0]-reference[i][0]==9 for i in range(159))
cases=0
for head in range(32):
    for free in range(32):
        tail=(head+free+1)&31
        for status in (0x20,0xa0,0xb0,0xa8,0xa4):
            th=(head+1)&7;tt=head&7
            cpu=CPU(O,head,tail,status,th,tt);pixels=cpu.line()
            assert pixels==reference,('DAC changed',head,free,status,[(a,b) for a,b in zip(reference,pixels) if a!=b][:3])
            assert cpu.transfers==80
            base=cpu.sym['un_uart']
            expected=(head+1)&31 if status&128 and free else head
            assert cpu.mem[base+42]==expected,(head,free,status,cpu.mem[base+42])
            fault=bool(status&128 and (not free or status&0x1c))
            assert (cpu.mem[base+34]==7)==fault
            paused=bool(status&128 and (fault or free-1<=15))
            assert (cpu.mem[0x21]&128==0)==paused
            if status&128 and free:assert cpu.mem[base+46+head]==0x7d
            assert cpu.sent==[0xa0+tt]
            cases+=1
for status,head,tail in ((0,1,0),(0x20,0,0),(0x20,7,7)):
    cpu=CPU(O,0,0,status,head,tail);assert cpu.line()==reference and not cpu.sent;cases+=1
# Loading/error raster has a different distribution of spare cycles.
for error in (1,255):
    runs=[]
    for path in (R/'build/endings/final',O):
        c=CPU(path,status=0xa0,th=1)
        c.mem[c.sym['render_lines_count']]=3;c.r[16]=error
        c.mem[c.sym['bounds']:c.sym['bounds']+80]=bytes(range(80))
        c.run(c.sym['walk_error_video'],c.sym['walk_error_frame_end'])
        # The first pulse was moved to align with Timer1. Pixel timing
        # relative to that pulse and the full-line cadence stay fixed.
        assert len(c.syncs)==3
        runs.append([(cycle-c.syncs[0],value) for cycle,value in c.pixels()])
    assert runs[0]==runs[1],('error raster changed',error)
# Audit complete frames as well as isolated UART paths: row-table advance,
# persistent setup registers, first/last HSYNC and 64K address crossings.
full_frames=0
for front in (0x1000,0xffd0):
 for status in (0x20,0xa0,0xb0):
  runs=[]
  for path in (R/'build/endings/final',O):
   c=CPU(path,status=status,th=1)
   c.ram=bytes((i*19+0x7e)&255 for i in range(100000))
   c.mem[c.sym['render_lines_count']]=118;c.mem[c.sym['walk_ready']]=1
   table=c.sym['walk_scanrows']
   c.mem[c.sym['walk_scanstart']:c.sym['walk_scanstart']+2]=table.to_bytes(2,'little')
   for y in range(119):c.mem[table+y*3:table+y*3+3]=(front+y*80).to_bytes(3,'big')
   c.run(c.sym['walk_video'],-1)
   runs.append((c.pixels(),c.syncs))
  assert runs[0]==runs[1],('Complete frame changed',front,status)
  assert len(runs[1][0])==118*161 and len(runs[1][1])==119
  full_frames+=1
report=dict(passed=True,uart_cases=cases,pixels_per_case=160,pixel_cycles=9,
    identical_dac_times_and_colors=True,spi_write_spacing_cycles=18,spi_read_latency_cycles=17,
    loading_raster_identical=True,full_frame_cases=full_frames,hardware_tested=False,
    flash_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'network-scanout-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
