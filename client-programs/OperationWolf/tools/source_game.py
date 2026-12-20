"""Offline instruction-executing reference for the first-stage game tick.

The console probe supplies the authentic stage-entry RAM/VDP state. Calls use
the original instructions and the original main-loop order; video waiting and
the sound driver are excluded from semantic tick comparisons.
"""
from pathlib import Path
import json
from sms_reference import SMSNative

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/port/game-source'
ROM=ROOT/'assets/Operation Wolf (U) [!].sms'

class SourceGame:
    def __init__(self,boot=True,stage=0):
        self.sms=SMSNative(ROM.read_bytes());self.cpu=self.sms.cpu;self.ticks=0;self.previous_buttons=0
        if boot:
            self.boot()
            if stage:self.enter_stage(stage)
    def enter_stage(self,stage):
        """Execute the original stage-entry path, including CHR and palettes."""
        assert 0<=stage<6
        s=self.sms;s.cpu.clear_breakpoint(0xff00)
        self.set(0xc102,stage);s.cpu.sp=0xdff0;s.cpu.pc=0x03c0
        s.cpu.set_breakpoint(0x04cf)
        for _ in range(262*500):
            s.run_scanline()
            if s.cpu.pc==0x04cf:break
        else:raise RuntimeError(('Stage entry did not finish',stage,hex(s.cpu.pc)))
        s.cpu.clear_breakpoint(0x04cf);s.cpu.set_breakpoint(0xff00)
        self.set(0xc1a0,1);self.set(0xc079,0);self.call(0x3433)
        self.ticks=0;self.previous_buttons=0
    def enter_ambush(self,stage=1,variant=0):
        """Run the original common entry with the surprise-attack flag set."""
        assert 1<=stage<=4 and variant in (0,1)
        self.set(0xc05a,1);self.set(0xc059,variant);self.enter_stage(stage)
    def boot(self):
        s=self.sms;s.cpu.set_breakpoint(0x04cf)
        while s.frame<800:
            f=s.frame
            pressed=40<=f<44 or 100<=f<104 or 180<=f<184 or 300<=f<304 or (f>360 and f%30<2)
            s.joy=0xef if pressed else 0xff
            s.run_scanline()
            if s.cpu.pc==0x04cf:break
        else:raise RuntimeError('Source did not enter the first stage')
        s.cpu.clear_breakpoint(0x04cf);s.cpu.set_breakpoint(0xff00)
        # The automated title route selects the phaser. Select the ROM's
        # joypad path and execute its real sensitivity initializer, so the
        # reference starts with a valid controller configuration.
        self.set(0xc1a0,1);self.set(0xc079,0);self.call(0x3433)
    def get(self,a):return self.sms.ram[a-0xc000]
    def set(self,a,v):self.sms._write(a,v)
    def call(self,address,a=None):
        c=self.cpu
        if a is not None:c.a=a
        c.sp=0xdff0;self.set(0xdff0,0);self.set(0xdff1,255)
        c.pc=address;c.ticks_to_stop=1000000
        for _ in range(100):
            c.run()
            if c.pc==0xff00:return
        raise RuntimeError(('Source call did not return',hex(address),hex(c.pc)))
    def camera(self):
        self.sms.bank[2]=3;self.sms._map_slot(2);self.call(0x8000)
    def tick(self,x=120,y=72,buttons=0):
        if self.get(0xc040) and self.get(0xc1f4):return
        if self.get(0xc1f1):self.call(0x0b76)
        self.camera();self.call(0x0d33)
        self.sms.bank[:]=[0,1,2];self.sms._map_all()
        self.call(0x0f29)
        for a in range(0xc20a,0xc234):self.set(a,224)
        self.set(0xc006,32 if buttons&1 else 0)
        self.set(0xc089,4 if buttons&~self.previous_buttons&2 else 0)
        self.previous_buttons=buttons
        self.set(0xc1a3,x);self.set(0xc1a2,y)
        for address in (0x11fc,0x55d2,0x56fe,0x52f8,0x2cd0,0x15c0,0x08aa):self.call(address)
        self.set(0xc10b,0)
        self.ticks+=1
    def save(self,name):
        OUT.mkdir(parents=True,exist_ok=True);s=self.sms
        (OUT/f'{name}.ram').write_bytes(s.ram)
        (OUT/f'{name}.vram').write_bytes(s.vram)
        (OUT/f'{name}.cram').write_bytes(s.cram)
        (OUT/f'{name}.json').write_text(json.dumps({'frame':s.frame,'ticks':self.ticks,
            'banks':s.bank,'vreg':list(s.vreg)},indent=2)+'\n')
        s.render().save(OUT/f'{name}.png')

if __name__=='__main__':
    g=SourceGame();g.save('entry')
    for i in range(1800):
        g.tick()
        if i in (0,119,359,719,1199,1799):g.save(f'tick-{i+1:04}')
    print('damage',g.get(0xc105),'quotas',[g.get(a) for a in (0xc170,0xc172,0xc174)])
