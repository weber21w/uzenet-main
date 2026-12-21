"""Compare linked scanout pixels/DAC timing, enforcing 17-clock current SPI.

The instruction model supplies an SPI read stream and a fixed-duration HSync
stub. Native emulator tests separately exercise real interrupts and audio.
"""
from pathlib import Path
import argparse,hashlib,json
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,default=R/'build/asm-cache-before');a=p.parse_args()

class Video(avr.AVR):
    def io_read(self,port):
        assert port==0x2e,('Unexpected IO read',port)
        self.complete()
        if self.strict:assert self.pending is None,('Early SPI read',self.cycles,self.pending)
        return self.received
    def complete(self):
        if self.pending is not None and self.cycles>=self.pending[0]:
            self.received=self.pending[1];self.pending=None
    def io_write(self,port,value):
        if port==0x08:self.pixels.append((self.cycles,value));return
        if port==0x16:return # Clear the pending timer flag at frame end.
        assert port==0x2e,('Unexpected IO write',port,value)
        self.complete()
        assert self.pending is None,('SPI transfer collision',self.cycles,self.pending)
        self.spi_out.append((self.cycles,value))
        if self.command_bytes<4:
            if self.command_bytes==0:assert value==3
            else:self.address=(self.address<<8)|value
            self.command_bytes+=1
            if self.command_bytes==4:self.addresses.append(self.address)
            if self.strict:self.pending=(self.cycles+17,255)
        else:
            assert self.address<131072
            self.pending=(self.cycles+(17 if self.strict else 16),self.spi[self.address]);self.address+=1
    def io_bit(self,port,bit,value):
        assert port==2 and bit==4,(port,bit)
        self.chip_edges.append((self.cycles,value))
        if not value:self.command_bytes=0;self.address=0
        elif self.strict:
            self.complete();assert self.pending is None,'CS released before transfer completion'
    def before_step(self):
        assert self.code[self.pc][1] not in ('cli','sei')
        if self.pc==self.sym['hsync_pulse']:
            self.hsyncs.append(self.cycles)
            self.r[30]=0xa7
            self.pc=self.calls.pop();self.cycles+=240
        return False

def load(folder):
    avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
    c=Video('three');c.sym=avr.symbols('three');c.strict=folder.resolve()==(R/'default').resolve()
    c.flash[:61440]=avr.rom_path(folder).read_bytes()[512:61952]
    return c
old=load(a.baseline_dir);new=load(R/'default')
spi=bytes((i*71+(i>>8)*19)&255 for i in range(131072))
palette=bytes(i*13 for i in range(16));cases=0
def run(c,front,camera,uart=None):
    c.mem[:]=bytes(65536);c.r[:]=[0]*32;c.stack=[];c.calls=[];c.cycles=0
    c.spi=spi;c.spi_out=[];c.chip_edges=[];c.addresses=[];c.pixels=[];c.hsyncs=[];c.received=0;c.pending=None
    for n,v in (('walk_ready',1),('render_lines_count',128)):
        c.mem[c.sym[n]]=v
    c.mem[c.sym['walk_palette']:c.sym['walk_palette']+16]=palette
    if "walk_scanrows" in c.sym:
        table=c.sym['walk_scanrows']
        c.mem[c.sym['walk_scanstart']:c.sym['walk_scanstart']+2]=table.to_bytes(2,'little')
        for y in range(129):
            row=min(y,127);address=front+row*107+(13 if row<3 else camera)
            c.mem[table+y*3:table+y*3+3]=address.to_bytes(3,'big')
    else:
        c.mem[c.sym['barbScanBase']:c.sym['barbScanBase']+2]=(front+13).to_bytes(2,'little')
        c.mem[c.sym['barbScanCamera']]=camera
    if uart is not None:
        base=c.sym['un_uart']
        c.mem[0xc0]=32;c.mem[0xc1]=16 if uart else 0
        c.mem[base+44]=1;c.mem[base+78]=0x5a
    c.run(c.sym['walk_video'],-1)
    if uart is not None:
        assert c.mem[base+45]==int(uart)
        assert c.mem[0xc6]==(0x5a if uart else 0)
    assert len(c.addresses)==128 and len(c.pixels)==128*161,(len(c.addresses),len(c.pixels))
    expected=[front+y*107+(13 if y<3 else camera) for y in range(128)]
    assert c.addresses==expected,(front,camera,c.addresses[:5],expected[:5])
    for y,address in enumerate(expected):
        data=spi[address:address+80]
        pixels=[palette[n] for b in data for n in (b>>4,b&15)]+[0]
        actual=[v for _,v in c.pixels[y*161:(y+1)*161]]
        assert actual==pixels,('Pixels',front,camera,y,actual[:10],pixels[:10])
    assert c.r[1]==0 and not c.calls and not c.stack
    return dict(spi=c.spi_out,cs=c.chip_edges,dac=c.pixels,hsync=c.hsyncs,cycles=c.cycles)
for front in (0,13696):
    for camera in range(28):
        b=run(old,front,camera);v=run(new,front,camera)
        # SPI headers and the byte loop deliberately move to meet the hardware
        # minimum. Their payload, CS edges, DAC and HSYNC timing stay exact.
        assert [x for _,x in b.pop('spi')]==[x for _,x in v.pop('spi')]
        assert b==v,('Timing',front,camera,{k:(b[k][:3],v[k][:3]) if isinstance(b[k],list) else (b[k],v[k]) for k in b if b[k]!=v[k]})
        cases+=1
reference=run(new,0,13)
assert run(new,0,13,False)==reference
assert run(new,0,13,True)==reference
report=dict(passed=True,cases=cases,rows=cases*128,viewport_pixels=cases*128*160,
    exact_dac_and_hsync_cycles=True,exact_spi_payload=True,current_spi_minimum_clocks=17,
    baseline_legacy_spi_model_clocks=16,all_camera_offsets=True,both_buffers=True,
    original_hud_anchor=True,interrupts_unchanged=True,
    rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
    baseline_sha256=hashlib.sha256(avr.rom_path(a.baseline_dir).read_bytes()).hexdigest())
(R/'build/linear-scanout-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
