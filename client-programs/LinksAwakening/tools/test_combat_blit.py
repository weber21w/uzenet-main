"""Exercise the linked packed compositor against a per-pixel oracle."""
import random
import unittest
from test_scanout import AVR,symbols
from paths import artifact

class CombatBlitTests(unittest.TestCase):
    def test_spi_flush_rows_and_transfer_boundaries(self):
        class Writer(AVR):
            def __init__(self):
                super().__init__('combat');self.ready=0;self.selected=False;self.sent=[]
            def io_bit(self,port,bit,value):
                if (port,bit)==(2,4):
                    self.assert_ready();self.selected=not value
            def assert_ready(self):
                assert self.cycles>=self.ready,('SPI transfer overlap',self.cycles,self.ready)
            def io_write(self,port,value):
                if port==0x2E:
                    self.assert_ready();assert self.selected
                    self.sent.append(value);self.ready=self.cycles+16
        s=symbols('combat');r=random.Random(8191)
        for count in (1,2,7,20):
            for row in range(0,32,4):
                c=Writer();tiles=bytes(r.randrange(256) for _ in range(2048))
                c.mem[s['pixels']:s['pixels']+2048]=tiles
                indices=[r.randrange(64) for _ in range(count)]
                c.mem[0xF00:0xF00+count]=bytes(i|128 for i in indices)
                c.setword(24,0x2345);c.setword(22,0xF00);c.r[20]=count;c.r[18]=row
                c.run(s['FlushRun'],-1)
                expected=[2,1,0x23,0x45]+[b for i in indices for b in tiles[i*32+row:i*32+row+4]]
                self.assertEqual(c.sent,expected);self.assertFalse(c.selected);self.assertEqual(c.r[1],0)

    def test_clipping_transparency_palettes_and_priority(self):
        cpu=AVR('combat');sym=symbols('combat');binary=artifact('combat','.bin').read_bytes()
        cpu.flash[:len(binary)]=binary;r=random.Random(9187)
        for case in range(600):
            source=[r.randrange(4) for _ in range(16)]
            background=[r.randrange(16) for _ in range(8)]
            start=r.randrange(16);left=r.randrange(8);count=r.randrange(1,min(16-start,8-left)+1)
            palette=r.randrange(2);priority=r.randrange(2)
            expected=background.copy()
            for x in range(count):
                c=source[start+x];old=background[left+x]
                if c and not (priority and 8<=old<12):expected[left+x]=c+(12 if palette else 4)
            mapped=[c+(12 if palette else 4) if c else 0 for c in source]
            cpu.mem[0x900:0x908]=bytes(mapped[i]*16+mapped[i+1] for i in range(0,16,2))
            cpu.mem[0xA00:0xA04]=bytes(background[i]*16+background[i+1] for i in range(0,8,2))
            cpu.setword(24,0x900);cpu.setword(22,0xA00)
            cpu.r[20]=start;cpu.r[18]=left;cpu.r[16]=count;cpu.r[14]=palette*2+priority*128;cpu.r[1]=0
            preserved={r:cpu.r[r] for r in [1,14,16,28,29]}
            cpu.r[12]=1;cpu.r[10]=8
            cpu.run(sym['BlitRows'],-1)
            actual=[c for b in cpu.mem[0xA00:0xA04] for c in (b>>4,b&15)]
            self.assertEqual(actual,expected,(case,start,left,count,palette,priority))
            self.assertEqual({r:cpu.r[r] for r in preserved},preserved,'AVR callee-saved registers')

    def test_remote_palette_and_registers(self):
        cpu=AVR('combat');s=symbols('combat');binary=artifact('combat','.bin').read_bytes();cpu.flash[:len(binary)]=binary
        r=random.Random(1729)
        for case in range(300):
            src=[r.randrange(4) for _ in range(16)];bg=[r.randrange(16) for _ in range(8)]
            start=r.randrange(16);left=r.randrange(8);count=r.randrange(1,min(16-start,8-left)+1);priority=r.randrange(2)
            expected=bg.copy()
            for x in range(count):
                c=src[start+x]
                if c and not(priority and 8<=bg[left+x]<12):expected[left+x]=12+c
            mapped=[c+4 if c else 0 for c in src]
            cpu.mem[0x900:0x908]=bytes(mapped[i]*16+mapped[i+1] for i in range(0,16,2))
            cpu.mem[0xa00:0xa04]=bytes(bg[i]*16+bg[i+1] for i in range(0,8,2))
            cpu.setword(24,0x900);cpu.setword(22,0xa00);cpu.r[20]=start;cpu.r[18]=left;cpu.r[16]=count;cpu.r[14]=64+priority*128
            cpu.r[12]=1;cpu.r[10]=8
            preserved={i:cpu.r[i] for i in [1,14,16,28,29]};cpu.run(s['BlitRows'],-1)
            self.assertEqual([c for b in cpu.mem[0xa00:0xa04] for c in (b>>4,b&15)],expected)
            self.assertEqual({i:cpu.r[i] for i in preserved},preserved)

if __name__=='__main__':unittest.main()
