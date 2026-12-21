"""Run linked blit/SPI instructions against independent pixel and bus models."""
import json
import random
from pathlib import Path
from spi_avr_model import AVR, symbols, artifact


class Bus(AVR):
    def __init__(self):
        super().__init__('spi')
        self.ram=bytearray(131072)
        self.selected=False
        self.phase=0
        self.address=0
        self.ready=0
        self.received=0
        self.command=0
    def io_bit(self, port, bit, value):
        if (port,bit)==(2,4):
            assert self.cycles>=self.ready, 'CS during unfinished byte'
            self.selected=not value
            self.phase=0
            self.address=0
    def io_write(self,port,value):
        if port!=0x2e or not self.selected:
            return
        assert self.cycles>=self.ready, 'overlapping SPI bytes'
        if self.phase==0:
            assert value in (2,3)
            self.command=value
        elif self.phase<4:
            self.address=(self.address<<8)|value
        elif self.command==2:
            self.ram[self.address%131072]=value
            self.address+=1
        else:
            self.received=self.ram[self.address%131072]
            self.address+=1
        self.phase+=1
        self.ready=self.cycles+16
    def io_read(self,port):
        assert port==0x2e and self.cycles>=self.ready
        return self.received


def check():
    rng=random.Random(144)
    sym=symbols('spi')
    program=artifact('spi','.bin').read_bytes()
    count=0
    for src_x in range(8):
        for dst_x in range(8):
            for length in range(1,min(8-src_x,8-dst_x)+1):
                cpu=AVR('spi')
                cpu.flash[:len(program)]=program
                source=bytes(rng.randrange(256) for _ in range(4))
                dest=bytearray(rng.randrange(256) for _ in range(4))
                expected=[v for b in dest for v in (b>>4,b&15)]
                pixels=[v for b in source for v in (b>>4,b&15)]
                for i in range(length):
                    if pixels[src_x+i]:
                        expected[dst_x+i]=pixels[src_x+i]
                expected=bytes((expected[i]<<4)|expected[i+1] for i in range(0,8,2))
                cpu.mem[0x2000:0x2004]=source
                cpu.mem[0x2100:0x2104]=dest
                cpu.setword(24,0x2000);cpu.setword(22,0x2100)
                cpu.r[20]=src_x;cpu.r[18]=dst_x;cpu.r[16]=length
                preserved=cpu.r[2:18]+cpu.r[28:30]
                cpu.run(sym['MoleBlitRow'],-1)
                assert cpu.mem[0x2100:0x2104]==expected, (src_x,dst_x,length)
                assert cpu.r[2:18]+cpu.r[28:30]==preserved and cpu.r[1]==0 and not cpu.stack
                count+=1
    for n in (1,2,7,20):
        for row in (0,4,28):
            cpu=Bus()
            slots=[(i*3)%64 for i in range(n)]
            data=bytes(rng.randrange(256) for _ in range(64*32))
            cpu.mem[sym['pixels']:sym['pixels']+len(data)]=data
            cpu.mem[0x2200:0x2200+n]=bytes(s|128 for s in slots)
            cpu.setword(24,0x2040);cpu.setword(22,0x2200);cpu.r[20]=n;cpu.r[18]=row
            cpu.run(sym['FlushRun'],-1)
            expected=b''.join(data[s*32+row:s*32+row+4] for s in slots)
            assert cpu.ram[0x12040:0x12040+len(expected)]==expected
            assert not cpu.selected and cpu.cycles>=cpu.ready
    # Substitute the same constant HSYNC cost in both profiles. This checks
    # relative scanline budgets, including the diagnostic tile-row boundary.
    intervals=[]
    for fallback in (False,True):
        cpu=Bus();cpu.flash[:len(program)]=program;lines=[]
        cpu.mem[sym['tile_table_lo']:sym['tile_table_lo']+2]=sym['mole_error_font'].to_bytes(2,'little')
        cpu.mem[sym['vram']:sym['vram']+360]=bytes([2])*360
        cpu.mem[sym['render_lines_count']]=144
        def hook():
            if cpu.pc==sym['hsync_pulse']:
                lines.append(cpu.cycles);cpu.cycles+=141;cpu.pc=cpu.calls.pop()
            return False
        cpu.before_step=hook
        cpu.run(sym['live_fallback' if fallback else 'live_render'],sym['text_frame_end'])
        delta=[b-a for a,b in zip(lines,lines[1:])]
        assert len(lines)==144 and len(set(delta))==1
        intervals.append(delta[0])
        if fallback:assert any(port==8 and value==255 for _,port,value in cpu.outputs)
    assert intervals[0]==intervals[1],intervals
    # Decode all 256 packed source-byte values through the linked fallback.
    def diagnostic_pixels(data):
        cpu=Bus();cpu.flash[:len(program)]=program
        font=sym['mole_error_font'];cpu.flash[font:font+len(data)]=data
        cpu.mem[sym['tile_table_lo']:sym['tile_table_lo']+2]=font.to_bytes(2,'little')
        ids=bytes(1+i%32 for i in range(360))
        cpu.mem[sym['vram']:sym['vram']+360]=ids
        cpu.mem[sym['render_lines_count']]=144
        def sync():
            if cpu.pc==sym['hsync_pulse']:
                cpu.cycles+=141;cpu.pc=cpu.calls.pop()
            return False
        cpu.before_step=sync
        cpu.run(sym['live_fallback'],sym['text_frame_end'])
        return {cycle:value for cycle,port,value in cpu.outputs if port==8},ids
    white,_=diagnostic_pixels(bytes([255])*512)
    pattern=bytes(range(256))*2
    decoded,ids=diagnostic_pixels(pattern)
    active=[cycle for cycle,value in white.items() if value==255]
    assert len(active)==23040,len(active)
    for i,cycle in enumerate(active):
        x=i%160;y=i//160;tile=ids[(y//8)*20+x//8]-1
        value=pattern[tile*16+(y%8)*2+(x%8)//4]
        expected=255 if (value>>(6-(x%4)*2))&3 else 0
        assert decoded[cycle]==expected,(x,y,value,decoded[cycle],expected)
    result=dict(blit_cases=count,flush_cases=12,pixels_exact=True,spi_minimum_clocks=16,
                diagnostic_scanlines=144,diagnostic_pixel_cases=23040,diagnostic_matches_spi_line_budget=True)
    print('PASS linked compositor and SPI writes:',json.dumps(result))
    artifact('spi','-instruction-tests.json').write_text(json.dumps(result,indent=2)+'\n')


if __name__=='__main__':
    check()
