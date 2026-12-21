"""Execute the linked renderer with cycle-timed SPI responses and check DAC."""
from test_scanout import AVR,symbols
import json
from paths import output

class SPI(AVR):
    def __init__(self,profile='sprites'):
        super().__init__(profile);self.ram=bytearray(131072)
        self.selected=False;self.phase=0;self.addr=0;self.ready=0;self.received=0
    def io_bit(self,port,bit,value):
        if (port,bit)==(2,4):
            assert self.cycles>=self.ready,('CS changed during SPI transfer',self.cycles,self.ready)
            self.selected=not value;self.phase=0;self.addr=0
    def io_write(self,port,value):
        if port!=0x2E or not self.selected:return
        assert self.cycles>=self.ready,('SPI write collision',self.cycles,self.ready)
        if self.phase==0:assert value==3;self.received=255
        elif self.phase<4:self.addr=(self.addr<<8)|value;self.received=255
        else:self.received=self.ram[self.addr%131072];self.addr+=1
        self.phase+=1;self.ready=self.cycles+16
    def io_read(self,port):
        assert port==0x2E,hex(port)
        assert self.cycles>=self.ready,('Early SPI read',self.cycles,self.ready)
        return self.received

def check(profile='sprites',origin=0x2000,stride=80,banner=0):
    lines=144 if profile in ('combat','boss') else 128
    sym=symbols(profile);cpu=SPI(profile)
    attrs=bytes((i*3)&7 for i in range(lines//8*20))
    palette=bytes((i*13+11)&255 for i in range(128))
    screen=bytes((i*29+7)&255 for i in range(lines*80))
    cpu.mem[sym['attributes']:sym['attributes']+len(attrs)]=attrs
    cpu.mem[sym['live_palette']:sym['live_palette']+128]=palette
    cpu.ram[0x12000:0x12000+len(screen)]=screen
    if profile in ('combat','boss'):
        cpu.mem[sym['live_origin']:sym['live_origin']+2]=origin.to_bytes(2,'little')
        cpu.mem[sym['live_stride']]=stride
        cpu.mem[sym['live_banner']]=banner
        cpu.mem[sym['banner_attributes']:sym['banner_attributes']+20]=bytes([7]*20)
        if banner:cpu.ram[0x10000+(banner<<8):0x10000+(banner<<8)+640]=bytes((i*7+3)&255 for i in range(640))
        cpu.ram[0x1a000:0x1f000]=bytes((i*37+i//80*17)&255 for i in range(20480))
    cpu.run(sym['live_render'],-1)
    outs=[(t,v) for t,p,v in cpu.outputs if p==8]
    assert len(outs)==lines*161,len(outs)
    for y in range(lines):
        line=outs[y*161:(y+1)*161]
        base=origin+y*stride if y<128 else 0x2000+y*80
        if banner and y>=136:base=(banner<<8)+(y-136)*80
        expected=[palette[(7 if banner and y>=136 else attrs[(y//8)*20+x//8])*16+((cpu.ram[0x10000+base+x//2]>>(0 if x&1 else 4))&15)] for x in range(160)]+[0]
        assert [v for t,v in line]==expected,('Pixels',y)
        assert {b[0]-a[0] for a,b in zip(line,line[1:])}=={9}
    periods=sorted(set(b-a for a,b in zip(cpu.syncs,cpu.syncs[1:])))
    offset=outs[0][0]-cpu.syncs[0]
    result=dict(periods=periods,first_pixel_offset=offset,first_hsync=cpu.syncs[0],pixels=lines*160,origin=origin,stride=stride,banner=banner)
    print(json.dumps(result));(output(profile)/'scanout.json').write_text(json.dumps(result,indent=2))
    assert periods==[1820],periods
    assert offset==298,offset
    blank=SPI(profile);blank.run(sym['live_blank'],-1)
    assert len(blank.syncs)==lines+1
    assert {b-a for a,b in zip(blank.syncs,blank.syncs[1:])}=={1820}
    return result
if __name__=='__main__':
    import sys
    profile=sys.argv[1] if len(sys.argv)>1 else 'sprites'
    result=check(profile)
    if profile=='combat':
        result['scrolling']=[check('combat',0xa02c,160),check('combat',0xbe00,80)]
        result['banners']=[check('combat',banner=0xf1),check('combat',0xa02c,160,banner=0xf4)]
    (output(profile)/'scanout.json').write_text(json.dumps(result,indent=2))
