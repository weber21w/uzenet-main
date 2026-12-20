"""Continuous original-ROM oracle for the explicitly seeded live prototype.

Initialization uses the prototype's declared source flags/options. Original
instructions, natural wait loops and phase-derived NMIs run without a native
state/result feed. Controller levels change only at publication boundaries.
"""
from apu_live import Primary
from check_phase_work import Phase
from check_source_phase import packet
from check_timed_world import Bus,Pads
from rom import ROOT
import check_nmi
import struct


class Oracle:
    def __init__(self,MPU,rom):
        self.primary=Primary(ROOT/'data/tests/source-nmi/reference-live').__enter__()
        self.phase=Phase(ROOT/'data/reference-source-phase/reference',packet(scan=240,dot=0,frame=2,ctrl=0x90,mask=0x1e,alignment=3,time=0,cycles=0)[:27])
        state=bytearray(2048);state[0]=0x90;state[1]=0x1e;state[0xe2]=1;state[0x7af]=2
        device=bytes([0x90])+bytes(7)+self.primary.state();self.pads=Pads(bytes(4),[],0)
        self.bus=Bus(rom,bytes(state),bytes(2340),device,self.primary,0,phase=self.phase,pads=self.pads)
        self.cpu=MPU(memory=self.bus,pc=0x84f3);self.bus.cpu=self.cpu
        self.events=0;self.foreground=0;self.handler=0;self.selected=0
    def root(self,pc):
        self.cpu.pc=pc;self.cpu.a=self.cpu.x=self.cpu.y=0;self.cpu.p=0x20;self.cpu.sp=0xfd
        self.bus[0x1fe:0x200]=[255,0x6f]
    def step(self):
        self.bus.pc=self.cpu.pc;self.cpu.step();self.phase.sync(self.cpu.processorCycles&0xffffffff)
    def drive(self,stop_on_nmi=False):
        count=0
        while self.cpu.pc!=0x7000:
            self.step();self.foreground+=1;count+=1
            assert count<3000000,('source observation bound',hex(self.cpu.pc))
            while self.phase.state[22]:
                self.selected=next((b for b in check_nmi.PRIORITY if self.bus[7]&b),0)
                saved_pc,saved_sp=self.cpu.pc,self.cpu.sp
                self.phase.command(0,4);self.cpu.nmi();self.events+=1
                while True:
                    self.step();self.handler+=1
                    assert not self.phase.state[22],'nested source NMI outside qualification'
                    if self.cpu.pc==saved_pc and self.cpu.sp==saved_sp:break
                self.primary.sync(self.cpu.processorCycles&0xffffffff)
                if stop_on_nmi:return
        assert not stop_on_nmi,'source gameplay returned unexpectedly'
    def initialize(self):
        self.root(0x84f3);self.drive();self.bus[0xe5]=0
        self.root(0x9a29);self.drive();self.bus[0x9c]=self.bus[0xe2]=0
        self.root(0x9a43)
    def next(self,raw,other=0):
        self.pads.live[:]=bytes([raw,other,0,0]);self.drive(True)
    def picture(self):
        return bytes(self.bus.nametables)+bytes(self.bus.palette)+bytes([self.bus.mask])+struct.pack('<H',self.bus.address)+bytes([self.selected])+self.bus.oam
    def close(self):
        self.phase.close();self.primary.__exit__(None,None,None)
