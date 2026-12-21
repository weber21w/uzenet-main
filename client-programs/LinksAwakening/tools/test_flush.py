"""Linked eight-row writer: bytes, SPI settling, ABI and previous-loop timing."""
import copy,json,unittest
from pathlib import Path
from check_spi_scanout import SPI
from test_scanout import symbols

class Writer(SPI):
    def __init__(self,profile):
        super().__init__(profile);self.gaps=[];self.previous_write=None
    def io_bit(self,port,bit,value):
        if (port,bit)==(2,4) and not value:self.previous_write=None
        super().io_bit(port,bit,value)
    def io_write(self,port,value):
        if port!=0x2e:return
        assert self.selected and self.cycles>=self.ready
        if self.previous_write is not None:self.gaps.append(self.cycles-self.previous_write)
        self.previous_write=self.cycles
        if self.phase==0:assert value==2
        elif self.phase<4:self.addr=(self.addr<<8)|value
        else:self.ram[self.addr%131072]=value;self.addr+=1
        self.phase+=1;self.ready=self.cycles+16

class Flush(unittest.TestCase):
    def test_all_run_lengths_flags_wrapping_and_previous_loop(self):
        templates={p:Writer(p) for p in ('combat','boss')}
        sy={p:symbols(p) for p in templates}
        cases=0;minimum=999;saved_cycles={}
        for count in range(1,21):
            for start in (0x234c,0xffe8):
                times={}
                for profile,template in templates.items():
                    capacity=sy[profile].get('scratch_capacity',52)
                    data=bytes((i*29+i//32*13)&255 for i in range(capacity*32))
                    slots=bytes(((capacity-1+i*17)%capacity)|((i%4)*64) for i in range(count))
                    expected=bytearray([165])*131072
                    for row in range(8):
                        at=0x10000+((start+row*80)&65535)
                        values=b''.join(data[(slot&63)*32+row*4:(slot&63)*32+row*4+4] for slot in slots)
                        for i,value in enumerate(values):expected[(at+i)%131072]=value
                    c=copy.copy(template);c.r=template.r.copy();c.mem=template.mem.copy()
                    c.ram=bytearray([165])*131072;c.stack=[];c.calls=[];c.outputs=[];c.gaps=[]
                    s=sy[profile];c.mem[s['pixels']:s['pixels']+len(data)]=data
                    c.mem[0x1100:0x1100+count]=slots
                    c.setword(24,start);c.setword(22,0x1100);c.r[20]=count
                    saved={i:(i*7)&255 for i in (*range(2,18),28,29)}
                    for i,value in saved.items():c.r[i]=value
                    c.run(s['FlushRows'],-1)
                    self.assertEqual(c.ram,expected,(profile,count,start))
                    self.assertEqual({i:c.r[i] for i in saved},saved)
                    self.assertEqual(c.r[1],0);self.assertFalse(c.selected)
                    self.assertFalse(c.stack);self.assertGreaterEqual(min(c.gaps),17)
                    times[profile]=c.cycles+4
                    if profile=='combat':minimum=min(minimum,min(c.gaps))
                delta=times['boss']-times['combat']
                self.assertEqual(delta,8*(count-1));saved_cycles[str(count)]=delta;cases+=1
        report=dict(passed=True,cases=cases,minimum_spi_gap=minimum,
                    scratch_tiles=sy['combat']['scratch_capacity'],
                    exact_full_spi_memory=True,saved_cycles_by_tiles=saved_cycles,
                    compared_with_retained_legacy_boss_loop=True)
        (Path(__file__).resolve().parents[1]/'default/combat/flush-instructions.json').write_text(json.dumps(report,indent=2))
        print(json.dumps(report))

if __name__=='__main__':unittest.main(verbosity=2)
