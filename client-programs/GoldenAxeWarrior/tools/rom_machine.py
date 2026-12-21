"""Offline SMS asset/behavior probe. Never linked into the Uzebox program.

Implements the cartridge mapper and enough Mode 4 I/O to observe this ROM.
VDP scanlines are coarse (not pixel/cycle accurate); use routines and captured
data as evidence, not this probe as a console-accuracy claim.
"""
from pathlib import Path
import json
import sys
import weakref
from build import ROOT, BUILD
sys.path.insert(0,str(BUILD/'python'))
from z80 import Z80Machine

class SmsProbe:
    def __init__(self,rom):
        self.rom=rom
        self.cpu=Z80Machine()
        self.mem=self.cpu.memory
        self.banks=[0,1,2]
        self.mapper=0
        self.cart_ram=bytearray(32768)
        self.vram=bytearray(16384)
        self.cram=bytearray(32)
        self.regs=bytearray(16)
        self.addr=0;self.code=0;self.latch=None;self.read_buffer=0
        self.line=0;self.status=0;self.line_irq=False;self.line_counter=0
        self.buttons=0;self.frames=0;self.psg=[]
        self.mem[:0xc000]=rom[:0xc000]
        # Native callback storage is not visible to Python's cycle collector.
        # Bound methods retain this probe (and every PSG trace/ROM) forever.
        # A proxy keeps callbacks valid while the caller owns the probe,
        # without a probe -> CPU -> bound-method -> probe ownership cycle.
        owner=weakref.proxy(self)
        self.cpu.set_write_callback(lambda address,value:owner.write(address,value))
        self.cpu.set_input_callback(lambda port:owner.input(port))
        self.cpu.set_output_callback(lambda port,value:owner.output(port,value))
    def remap(self):
        for slot,bank in enumerate(self.banks):
            start=slot*0x4000
            self.mem[start:start+0x4000]=self.rom[(bank&15)*0x4000:((bank&15)+1)*0x4000]
        self.mem[:0x400]=self.rom[:0x400]
        if self.mapper&8:
            base=0x4000 if self.mapper&4 else 0
            self.mem[0x8000:0xc000]=self.cart_ram[base:base+0x4000]
    def write(self,address,value):
        if address>=0xc000:
            self.mem[address]=value
            self.mem[address^0x2000]=value
            if address>=0xfffc:
                if address==0xfffc:self.mapper=value
                else:self.banks[address-0xfffd]=value
                self.remap()
        elif address>=0x8000 and self.mapper&8:
            base=0x4000 if self.mapper&4 else 0
            self.cart_ram[base+address-0x8000]=value
            self.mem[address]=value
    def input(self,port):
        port&=255
        if 0x80<=port<0xc0:port=0xbe|(port&1)
        if port==0x7e:return self.line if self.line<219 else self.line-6
        if port==0x7f:return 0
        if port==0xbf:
            result=self.status;self.status=0;self.line_irq=False;self.latch=None
            return result
        if port==0xbe:
            result=self.read_buffer
            self.read_buffer=self.vram[self.addr];self.addr=(self.addr+1)&0x3fff
            self.latch=None
            return result
        if port==0xdc:return 255^self.buttons
        return 255
    def output(self,port,value):
        port&=255
        # The ROM's palette-remap routine writes VDP control through $BD.
        # SMS decodes A0, not the entire $BE/$BF address pair.
        if 0x80<=port<0xc0:port=0xbe|(port&1)
        if port==0xbf:
            if self.latch is None:self.latch=value
            else:
                self.code=value>>6;self.addr=((value&63)<<8)|self.latch
                if self.code==2:self.regs[value&15]=self.latch
                elif self.code==0:
                    self.read_buffer=self.vram[self.addr];self.addr=(self.addr+1)&0x3fff
                self.latch=None
        elif port==0xbe:
            self.latch=None
            if self.code==3:self.cram[self.addr&31]=value&63
            else:self.vram[self.addr]=value
            self.read_buffer=value
            self.addr=(self.addr+1)&0x3fff
        elif port==0x7f:self.psg.append((self.frames,self.line,value))
    def frame(self,buttons=0):
        self.buttons=buttons
        for line in range(262):
            self.line=line
            if line==192:self.status|=0x80
            if line<=192:
                if not self.line_counter:
                    self.line_counter=self.regs[10];self.line_irq=True
                else:self.line_counter-=1
            else:self.line_counter=self.regs[10]
            if ((self.status&0x80) and (self.regs[1]&0x20)) or (self.line_irq and (self.regs[0]&0x10)):
                self.cpu.on_handle_active_int()
            self.cpu.ticks_to_stop=228
            self.cpu.run()
        self.frames+=1
    def tile(self,index,palette=0,hflip=False,vflip=False):
        pixels=[]
        for y in range(8):
            at=index*32+(7-y if vflip else y)*4
            planes=self.vram[at:at+4]
            for x in range(8):
                shift=x if hflip else 7-x
                color=sum(((planes[b]>>shift)&1)<<b for b in range(4))
                pixels.append(palette*16+color)
        return pixels
    def image(self,sprites=True):
        from PIL import Image
        out=Image.new('RGB',(256,192));px=out.load()
        colors=[((v&3)*85,((v>>2)&3)*85,((v>>4)&3)*85) for v in self.cram]
        priority=set()
        base=(self.regs[2]&14)<<10
        for ty in range(24):
            for tx in range(32):
                at=base+(ty*32+tx)*2
                entry=self.vram[at]|self.vram[at+1]<<8
                tile=self.tile(entry&511,(entry>>11)&1,entry&512,entry&1024)
                for y in range(8):
                    for x in range(8):
                        color=tile[y*8+x]
                        px[tx*8+x,ty*8+y]=colors[color]
                        if entry&4096 and color&15:priority.add((tx*8+x,ty*8+y))
        if sprites:
            base=(self.regs[5]&126)<<7
            active=[]
            for i in range(64):
                y=self.vram[base+i]
                if y==208:break
                y=y+1 if y<240 else y-255
                x=self.vram[base+128+2*i]-(8 if self.regs[0]&8 else 0)
                t=self.vram[base+129+2*i]|((self.regs[6]&4)<<6)
                height=16 if self.regs[1]&2 else 8
                if height==16:t&=~1
                active.append((x,y,t,height))
            for x,y,t,h in reversed(active):
                for dy in range(h):
                    tile=self.tile(t+dy//8,1)
                    for dx in range(8):
                        c=tile[(dy&7)*8+dx]
                        if c&15 and 0<=x+dx<256 and 0<=y+dy<192 and (x+dx,y+dy) not in priority:
                            px[x+dx,y+dy]=colors[c]
        return out
    def save(self,name):
        path=BUILD/'probe';path.mkdir(parents=True,exist_ok=True)
        (path/f'{name}.ram').write_bytes(bytes(self.mem[0xc000:0xe000]))
        (path/f'{name}.vram').write_bytes(self.vram)
        (path/f'{name}.cpu').write_bytes(self.cpu.get_state_view())
        (path/f'{name}.sram').write_bytes(self.cart_ram)
        (path/f'{name}.json').write_text(json.dumps({'frame':self.frames,'pc':self.cpu.pc,'banks':self.banks,
            'regs':list(self.regs),'cram':list(self.cram),'mode':self.mem[0xc01d],
            'mapper':self.mapper,'addr':self.addr,'code':self.code,'latch':self.latch,
            'read_buffer':self.read_buffer,'status':self.status,'line_counter':self.line_counter,
            'line_irq':self.line_irq},indent=2))
        self.image().save(path/f'{name}.png')
    @classmethod
    def load(cls,name):
        p=cls((ROOT/'assets/Golden Axe Warrior (1991)(Sega).bin').read_bytes())
        path=BUILD/'probe';state=json.loads((path/f'{name}.json').read_text())
        p.cpu.get_state_view()[:]=(path/f'{name}.cpu').read_bytes()
        p.vram[:]=(path/f'{name}.vram').read_bytes()
        p.cart_ram[:]=(path/f'{name}.sram').read_bytes()
        for key in ('banks','mapper','addr','code','latch','read_buffer','status','line_counter','line_irq'):
            setattr(p,key,state[key])
        p.frames=state['frame'];p.regs[:]=bytes(state['regs']);p.cram[:]=bytes(state['cram'])
        return p

if __name__=='__main__':
    p=SmsProbe((ROOT/'assets/Golden Axe Warrior (1991)(Sega).bin').read_bytes())
    for f in range(900):
        p.frame(16 if 600<=f<604 or 800<=f<804 else 0)
        if f in (119,359,599,699,899):
            name=f'boot-{f+1}';p.save(name)
            print(name,hex(p.cpu.pc),p.mem[0xc01d],p.banks,flush=True)
