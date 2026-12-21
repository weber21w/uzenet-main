"""Linked serial GPIO reader: both ports, ABI, ignored bits and exact clocks."""
import copy,json,unittest
from pathlib import Path
from test_scanout import AVR,symbols
ROOT=Path(__file__).resolve().parents[1]

class Pad(AVR):
    def reset(self,p1,p2):
        self.r=[0]*32;self.mem=bytearray(65536);self.stack=[];self.calls=[];self.outputs=[]
        self.cycles=0;self.c=self.z=0;self.pads=(p1,p2);self.port=251;self.latches=[];self.edges=[];self.reads=0;self.falls=0;self.latched=False;self.reset_called=False
        for i in (*range(2,18),28,29):self.r[i]=(i*7)&255
    def io_bit(self,port,bit,value):
        assert port==2 and bit in (2,3),(port,bit)
        self.port=(self.port&~(1<<bit))|(value<<bit)
        assert self.port&~12==251&~12
        if bit==2:
            self.latches.append((self.cycles,value))
            if value:self.latched=True;self.falls=0
        else:
            self.edges.append((self.cycles,value))
            if not value:self.falls+=1
    def io_read(self,port):
        assert port==0
        if not self.latched:return 252
        assert self.falls>0
        self.reads+=1;bit=self.falls-1
        return 252|(1-((self.pads[0]>>bit)&1))|((1-((self.pads[1]>>bit)&1))<<1)
    def io_write(self,port,value):
        assert port==16;self.reset_called=True

class Controllers(unittest.TestCase):
    def test_serial_ports_clocks_abi_and_ignored_upper_buttons(self):
        template=Pad('combat');s=symbols('combat')
        template.code[s['SoftReset']]=(2,'out','0x10,r1',None);template.code[s['SoftReset']+2]=(2,'ret','',None)
        cases=[(a,b) for a in range(256) for b in (0,255,a,a^255)]+[(1<<a,1<<b) for a in range(8) for b in range(8)]
        timing=set()
        for p1,p2 in cases:
            cpu=copy.copy(template);cpu.reset(p1|0xa500,p2|0x5a00)
            saved={i:cpu.r[i] for i in (*range(2,18),28,29)};cpu.run(s['ReadControllers'],-1)
            self.assertEqual(cpu.mem[s['joypad1_status_lo']],p1);self.assertEqual(cpu.mem[s['joypad2_status_lo']],p2)
            self.assertEqual((cpu.reads,cpu.falls,len(cpu.edges),cpu.port),(8,8,16,251))
            self.assertEqual(cpu.reset_called,p1==15 or p2==15)
            self.assertGreaterEqual(cpu.latches[1][0]-cpu.latches[0][0],12)
            self.assertTrue(all(b[0]-a[0]>=12 for a,b in zip(cpu.edges,cpu.edges[1:])))
            self.assertEqual({i:cpu.r[i] for i in saved},saved);self.assertEqual(cpu.r[1],0)
            if not cpu.reset_called:timing.add(cpu.cycles+4)
            for port,value in enumerate((p1,p2)):
                cpu.r[24]=port;cpu.r[25]=165;cpu.run(s['ReadJoypad'],-1);self.assertEqual(cpu.word(24),value)
        self.assertEqual(len(timing),1)
        old=Pad('boss');before=symbols('boss');old.reset(0,0);old.run(before['ReadControllers'],-1)
        old_cycles=old.cycles+4;new_cycles=timing.pop()
        self.assertEqual(old.falls,16);self.assertLess(new_cycles,old_cycles)
        report=dict(passed=True,cases=len(cases),ports=2,bits_per_port=8,old_bits_per_port=16,controller_cycles=new_cycles,old_controller_cycles=old_cycles,cycles_saved=old_cycles-new_cycles,minimum_settling_cycles=12,upper_buttons_ignored=True,zero_extended_readjoypad=True,callee_saved_registers_preserved=True,soft_reset_preserved=True)
        (ROOT/'default/combat/controller-instructions.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))

if __name__=='__main__':unittest.main(verbosity=2)
