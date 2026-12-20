#!/usr/bin/env python3
from __future__ import annotations
import argparse, json, time
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'build/python'))
from PIL import Image
import z80

TICKS_PER_LINE=228
LINES_PER_FRAME=262
VISIBLE_LINES=192

def sms_color(v:int):
    return ((v&3)*85, ((v>>2)&3)*85, ((v>>4)&3)*85)

class SMSNative:
    def __init__(self,rom:bytes):
        self.rom=rom; self.pages=max(1,len(rom)//0x4000)
        self.cpu=z80.Z80Machine()
        self.ram=bytearray(0x2000);self.cart_ram=bytearray(0x8000)
        self.bank=[0,1,2];self.mapper_ctrl=0
        self.vram=bytearray(0x4000);self.cram=bytearray(0x20);self.vreg=bytearray(16)
        self.vaddr=0;self.vcode=0;self.vlatch=None;self.vbuf=0;self.status=0
        self.line=0;self.frame=0;self.line_counter=0
        self.line_irq=False;self.vblank_irq=False
        self.joy=0xff;self.joy2=0xff;self.port3f=0xff;self.vram_writes=0;self.cram_writes=0
        self._map_all()
        self.cpu.pc=0;self.cpu.sp=0xdff0
        self.cpu.set_write_callback(self._write)
        self.cpu.set_input_callback(self._input)
        self.cpu.set_output_callback(self._output)
    def _rompage(self,n):
        n%=self.pages;return self.rom[n*0x4000:(n+1)*0x4000]
    def _map_all(self):
        # Standard Sega mapper: first 1 KiB fixed to bank 0, rest of slot 0 banked.
        p0=self._rompage(self.bank[0]);p1=self._rompage(self.bank[1]);p2=self._rompage(self.bank[2])
        self.cpu.memory[0:0x400]=self.rom[0:0x400]
        self.cpu.memory[0x400:0x4000]=p0[0x400:]
        self.cpu.memory[0x4000:0x8000]=p1
        if self.mapper_ctrl&0x08:
            base=0x4000 if self.mapper_ctrl&0x04 else 0
            self.cpu.memory[0x8000:0xc000]=self.cart_ram[base:base+0x4000]
        else:self.cpu.memory[0x8000:0xc000]=p2
        self.cpu.memory[0xc000:0xe000]=self.ram
        self.cpu.memory[0xe000:0x10000]=self.ram
    def _map_slot(self,slot):
        if slot==0:
            p=self._rompage(self.bank[0]);self.cpu.memory[0x400:0x4000]=p[0x400:]
        elif slot==1:self.cpu.memory[0x4000:0x8000]=self._rompage(self.bank[1])
        elif slot==2:
            if self.mapper_ctrl&0x08:
                base=0x4000 if self.mapper_ctrl&0x04 else 0;self.cpu.memory[0x8000:0xc000]=self.cart_ram[base:base+0x4000]
            else:self.cpu.memory[0x8000:0xc000]=self._rompage(self.bank[2])
    def _write(self,a,v):
        a&=0xffff;v&=0xff
        if a>=0xc000:
            off=a&0x1fff;self.ram[off]=v
            self.cpu.memory[0xc000+off]=v;self.cpu.memory[0xe000+off]=v
            if a>=0xfffc:
                n=a-0xfffc
                if n==0:self.mapper_ctrl=v;self._map_slot(2)
                else:self.bank[n-1]=v;self._map_slot(n-1)
        elif 0x8000<=a<0xc000 and self.mapper_ctrl&0x08:
            base=0x4000 if self.mapper_ctrl&0x04 else 0;self.cart_ram[base+a-0x8000]=v;self.cpu.memory[a]=v
        # Writes to ROM space are ignored.
    def _input(self,p):
        p&=0xff
        if (p&0xc0)==0x40:
            # Approximate counters at the current scanline boundary.
            return 0 if p&1 else self.line&0xff
        if (p&0xc0)==0x80:
            if p&1:
                r=self.status;self.status&=0x1f;self.vblank_irq=False;self.line_irq=False;self.vlatch=None
                return r
            r=self.vbuf;self.vbuf=self.vram[self.vaddr&0x3fff];self.vaddr=(self.vaddr+1)&0x3fff;return r
        if p in (0xdc,0xc0):return self.joy
        if p in (0xdd,0xc1):return self.joy2
        return 0xff
    def _output(self,p,v):
        p&=0xff;v&=0xff
        if (p&0xc0)==0x80:
            if p&1:
                if self.vlatch is None:self.vlatch=v
                else:
                    lo=self.vlatch;hi=v;self.vlatch=None
                    self.vcode=(hi>>6)&3;self.vaddr=((hi&0x3f)<<8)|lo
                    if self.vcode==2:
                        reg=hi&0x0f;self.vreg[reg]=lo
                        if reg==10:self.line_counter=lo
                    elif self.vcode==0:
                        self.vbuf=self.vram[self.vaddr&0x3fff];self.vaddr=(self.vaddr+1)&0x3fff
            else:
                if self.vcode==3:self.cram[self.vaddr&0x1f]=v;self.cram_writes+=1
                else:self.vram[self.vaddr&0x3fff]=v;self.vram_writes+=1
                self.vaddr=(self.vaddr+1)&0x3fff
        elif (p&0xc0)==0x40:
            pass
        elif p==0x3f:self.port3f=v
    def irq_active(self):
        return bool((self.vblank_irq and (self.vreg[1]&0x20)) or (self.line_irq and (self.vreg[0]&0x10)))
    def run_scanline(self):
        # Present an asserted interrupt line before executing this scanline.
        if self.irq_active():self.cpu.on_handle_active_int()
        self.cpu.ticks_to_stop=TICKS_PER_LINE
        self.cpu.run()
        # VDP line counter is clocked on active display lines. Trigger on underflow.
        if self.line<VISIBLE_LINES:
            if self.line_counter==0:
                self.line_counter=self.vreg[10];self.line_irq=True
            else:self.line_counter=(self.line_counter-1)&0xff
        self.line+=1
        if self.line==VISIBLE_LINES:
            self.status|=0x80;self.vblank_irq=True
        if self.line>=LINES_PER_FRAME:
            self.line=0;self.frame+=1;self.line_counter=self.vreg[10]
            return True
        return False
    def run_frame(self):
        start=self.frame
        while self.frame==start:self.run_scanline()
    def render(self):
        im=Image.new('RGB',(256,192),sms_color(self.cram[self.vreg[7]&0x0f]));px=im.load()
        nt=((self.vreg[2]&0x0e)<<10)&0x3fff;hs=self.vreg[8];vs=self.vreg[9]
        for sy in range(192):
            wy=(sy+vs)&0xff;ty=(wy>>3)%28;py=wy&7
            scrollx=0 if ((self.vreg[0]&0x40) and sy<16) else hs
            for sx in range(256):
                wx=(sx-scrollx)&0xff;tx=wx>>3;pxx=wx&7;ent=(nt+(ty*32+tx)*2)&0x3fff
                lo=self.vram[ent];hi=self.vram[(ent+1)&0x3fff];tile=lo|((hi&1)<<8)
                yy=7-py if hi&4 else py;xx=7-pxx if hi&2 else pxx;o=(tile*32+yy*4)&0x3fff;bit=7-xx
                ci=sum(((self.vram[(o+k)&0x3fff]>>bit)&1)<<k for k in range(4))
                px[sx,sy]=sms_color(self.cram[((hi>>3)&1)*16+ci])
        sat=((self.vreg[5]&0x7e)<<7)&0x3fff;base=256 if self.vreg[6]&4 else 0;sprites=[]
        for i in range(64):
            yy=self.vram[(sat+i)&0x3fff]
            if yy==0xd0:break
            y=yy+1;y-=256 if y>=240 else 0;x=self.vram[(sat+0x80+i*2)&0x3fff];t=self.vram[(sat+0x81+i*2)&0x3fff]+base
            sprites.append((x,y,t))
        sprite_height=16 if (self.vreg[1]&0x02) else 8
        for x,y,t in reversed(sprites):
            if sprite_height==16:t&=0x1fe
            for yy in range(sprite_height):
                sy=y+yy
                if not 0<=sy<192:continue
                tile=t+(yy>>3);o=(tile*32+(yy&7)*4)&0x3fff
                for xx in range(8):
                    sx=x+xx
                    if not 0<=sx<256:continue
                    bit=7-xx;ci=sum(((self.vram[(o+k)&0x3fff]>>bit)&1)<<k for k in range(4))
                    if ci:px[sx,sy]=sms_color(self.cram[16+ci])
        return im

def run(rom:bytes,frames:int,out:Path,press=True):
    s=SMSNative(rom);out.mkdir(parents=True,exist_ok=True);caps=[];last_vw=-1;last_cram=None;t=time.time()
    for _ in range(frames):
        f=s.frame;joy=0xff
        if press:
            if 40<=f<44 or 100<=f<104 or 180<=f<184 or 300<=f<304:joy&=~0x10
            if f>360 and f%30<2:joy&=~0x10
        s.joy=joy;s.run_frame()
        cram=bytes(s.cram)
        changed=cram!=last_cram or s.vram_writes-last_vw>2048 or s.frame in (1,30,60,90,120,180,240,300,420,600,900,1200,1800)
        if changed:
            p=out/f'frame_{s.frame:04d}.png';s.render().save(p);(out/f'frame_{s.frame:04d}.vram').write_bytes(s.vram);(out/f'frame_{s.frame:04d}.cram').write_bytes(s.cram);caps.append(p.name);last_vw=s.vram_writes;last_cram=cram
            print('capture',s.frame,'pc',hex(s.cpu.pc),'cram_nz',sum(bool(x) for x in s.cram),'vw',s.vram_writes,'banks',s.bank)
    state={'frames':s.frame,'pc':s.cpu.pc,'sp':s.cpu.sp,'banks':s.bank,'vreg':list(s.vreg),'cram':list(s.cram),'vram_writes':s.vram_writes,'cram_writes':s.cram_writes,'captures':caps,'elapsed':time.time()-t}
    (out/'run.json').write_text(json.dumps(state,indent=2));print(json.dumps(state,indent=2));return s

def main():
    ap=argparse.ArgumentParser();ap.add_argument('rom',type=Path);ap.add_argument('--frames',type=int,default=600);ap.add_argument('--output',type=Path,required=True);ap.add_argument('--no-input',action='store_true');a=ap.parse_args();run(a.rom.read_bytes(),a.frames,a.output,not a.no_input)
if __name__=='__main__':main()
