#!/usr/bin/env python3
"""Execute the generated AVR mixer, checking sample math, ABI and sync edges."""
from pathlib import Path
import json,random,re,sys,tempfile,argparse
parser=argparse.ArgumentParser();parser.add_argument('--slots',type=int,choices=(4,6),default=6);slots=parser.parse_args().slots
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from avr_cycle_sim import Cpu,Program

class AudioCpu(Cpu):
    def __init__(self,p):super().__init__(p);self.edges=[]
    def step(self):
        ins=self.program.instructions[self.pc];op,args=ins.op,ins.args
        if op=='muls':
            a,b=[self.r[self.register(a)] for a in args];a=a-256 if a&128 else a;b=b-256 if b&128 else b
            value=(a*b)&65535;self.r[0]=value&255;self.r[1]=value>>8
            self.zero=value==0;self.carry=bool(value&32768);self.cycles+=2;self.pc+=1;return True
        if op in ('asr','ror'):
            d=self.register(args[0]);v=self.r[d];old=self.carry;self.carry=bool(v&1)
            self.r[d]=(v>>1)|((v&128) if op=='asr' else (128 if old else 0))
            self.zero=self.r[d]==0;self.cycles+=1;self.pc+=1;return True
        if op=='sbi':
            self.edges.append(self.cycles+2);self.cycles+=2;self.pc+=1;return True
        return super().step()

symbols={'namco_phase':0x300,'namco_controls':0x350,'namco_queue_read':0x320,
         'namco_queue_write':0x321,'namco_active_offset':0x322,'namco_countdown':0x323,
         'namco_underruns':0x324,'sound_enabled':0x340,'namco_last_sample':0x341,'namco_waves':0x4000}
source=(root/'arcade/generated/namco_mixer.s').read_text()
packed='DD_AUDIO_PACKED' in source
packet=13 if packed else 16
voice_bytes=4 if packed else 5
source=source.replace('NAMCO_QUEUE_SLOTS*13',str(slots*13)).replace('NAMCO_QUEUE_SLOTS',str(slots))
source=source.replace('_SFR_IO_ADDR(SYNC_PORT)','11').replace('SYNC_PIN','0').replace('_SFR_MEM_ADDR(OCR2A)','179')
source=re.sub(r'\bZL\b','r30',source);source=re.sub(r'\bZH\b','r31',source)
wave_text=(root/'arcade/generated/namco_waves.s').read_text()
waves=bytes(int(v) for line in wave_text.splitlines() if '.byte' in line for v in line.split('.byte')[1].split(','))
randomizer=random.Random(7800);cases=0
with tempfile.TemporaryDirectory() as temp:
    path=Path(temp)/'mixer.s';path.write_text(source);program=Program(path,symbols)
    for phase in (0,1,2,4):
        for _ in range(512):
            cpu=AudioCpu(program);cpu.r=[randomizer.randrange(256) for _ in range(32)];cpu.r[30]=phase
            before=cpu.r[:];cpu.flash[0x4000:0x4100]=waves;expected=0;states=[]
            read=randomizer.randrange(slots);write=randomizer.randrange(slots);countdown=randomizer.choice([0,1,1,2,8,125,126,133,134,255])
            cpu.sram[0x320:0x325]=bytes([read*packet if packed else read,write*packet if packed else write,read*packet,countdown,0])
            for slot in range(slots):
                for n in range(3):
                    step=randomizer.randrange(1<<24);wave=randomizer.randrange(8)*32;volume=randomizer.randrange(16)
                    at=0x350+slot*packet+n*voice_bytes
                    if packed:cpu.sram[at:at+4]=((step&0x1fffff)|(wave<<16)).to_bytes(3,'little')+bytes([volume])
                    else:cpu.sram[at:at+5]=step.to_bytes(3,'little')+bytes([wave,volume])
                cpu.sram[0x350+slot*packet+packet-1]=randomizer.choice([125,126,133,134])
            for n in range(3):
                pos=randomizer.randrange(1<<21);step=randomizer.randrange(1<<24)
                at=0x350+read*packet+n*voice_bytes;step=int.from_bytes(cpu.sram[at:at+3],'little');wave,volume=(cpu.sram[at+2]&224,cpu.sram[at+3]) if packed else cpu.sram[at+3:at+5]
                if packed:step&=0x1fffff
                cpu.sram[0x300+n*3:0x303+n*3]=pos.to_bytes(3,'little')
                pos=(pos+step)&((1<<21)-1);states.append(pos)
                sample=waves[wave+(pos>>16)];sample=sample-256 if sample&128 else sample
                expected+=sample*volume
            enabled=randomizer.randrange(2);cpu.sram[0x340]=enabled
            cycles=cpu.run('update_sound')
            assert cycles==(196 if phase in (1,2) else 195),(phase,cycles,countdown,read,write)
            assert cpu.edges==([62] if phase==1 else [129] if phase==2 else []),(phase,cpu.edges)
            value=(expected//4+128) if enabled else 128
            assert cpu.sram[179]==cpu.sram[0x341]==value,(expected,cpu.sram[179],value)
            assert cpu.sp==0xefff and cpu.r[1]==0
            for r in range(2,30):assert cpu.r[r]==before[r],r
            for n,pos in enumerate(states):assert int.from_bytes(cpu.sram[0x300+n*3:0x303+n*3],'little')==pos
            if countdown==1:
                if read!=write:
                    read=(read+1)%slots;assert cpu.sram[0x320]==(read*packet if packed else read) and cpu.sram[0x322]==read*packet
                    assert cpu.sram[0x323]==cpu.sram[0x350+read*packet+packet-1]
                else:assert cpu.sram[0x323]==8 and cpu.sram[0x324]==1
            else:assert cpu.sram[0x323]==(countdown-1)&255 and cpu.sram[0x320]==(read*packet if packed else read)
            cases+=1
print(f'Namco-style AVR mixer: PASS ({cases} samples, all video phases, signed mixing, phase carry/wrap, mute, ABI, FIFO swaps/empty/wrap; HSYNC 196 cycles; sync edges 62/129)')
