#!/usr/bin/env python3
"""Audit the existing linked ROM against Barbarian's 18 OUT / 17 IN rule.

Instruction-start timestamps include the preceding OUT's own clock. No ROM
rebuild is performed. Interrupt-free execution gives the shortest gaps.
"""
import hashlib,json
from pathlib import Path
from avr_model import AVR

root=Path(__file__).resolve().parents[1]
sym={v[-1]:int(v[0],16)&65535 for line in (root/'default/network-validation/MEGALEMM.sym').read_text().splitlines() if len(v:=line.split())==3}

class Probe(AVR):
    def __init__(self):
        super().__init__(None)
        self.last=None;self.reads=[];self.writes=[];self.cs=[];self.events=[]
    def io_write(self,port,value):
        if port!=46:return
        self.events.append(('out',self.cycles))
        if self.last is not None:
            self.writes.append(self.cycles-self.last)
            assert self.writes[-1]>=18,('early OUT',hex(self.pc),self.writes[-1])
        self.last=self.cycles
    def io_read(self,port):
        if port==46:
            self.events.append(('in',self.cycles))
            if self.last is not None:
                self.reads.append(self.cycles-self.last)
                assert self.reads[-1]>=17,('early IN',hex(self.pc),self.reads[-1])
            return 0x5a
        return self.mem[32+port]
    def io_bit(self,port,bit,value):
        if (port,bit)!=(2,4):return
        if value and self.last is not None:
            self.cs.append(self.cycles-self.last)
            assert self.cs[-1]>=17,('early CS',hex(self.pc),self.cs[-1])
        if not value:self.last=None
    def call(self,name,**args):
        for r,value in args.items():self.setword(int(r[1:]),value)
        # All sequential caller instructions in this ROM are absolute CALLs.
        self.cycles+=4;self.calls=[0];self.run(sym[name],0)

results={};cases=0
def record(name,c):
    global cases
    cases+=1
    row=results.setdefault(name,{'out_to_out':[],'out_to_in':[],'out_to_cs':[]})
    row['out_to_out']+=c.writes;row['out_to_in']+=c.reads;row['out_to_cs']+=c.cs

for name in ('SpiRamReadInto','SpiRamWriteFrom'):
    for length in (1,2,3,8,16,32,57,128,255,256,3072):
        for bank in (0,1):
            c=Probe();c.call(name,r24=bank,r22=65520,r20=0x400,r18=length)
            record(name,c)

for length in (1,2,3,8,57,128,256):
    c=Probe();c.call('SpiRamSeqReadStart',r24=1,r22=0xf800)
    c.call('SpiRamSeqReadInto',r24=0x400,r22=length)
    c.call('SpiRamSeqReadInto',r24=0x600,r22=length)
    c.call('SpiRamSeqReadEnd');record('sequential_read',c)
for length in (1,2,3,48):
    c=Probe();c.call('SpiRamSeqWriteStart',r24=1,r22=0xf800)
    for _ in range(length):c.call('SpiRamSeqWriteU8',r24=0x5a)
    c.call('SpiRamSeqWriteEnd');record('sequential_write',c)

# Actual linked raster entry -> first packed pixel, followed by every byte.
# Replace HSYNC with a zero-cost return, shortening rather than padding gaps.
payload={}
for name in ('bumble_spi_line','bumble_sram_line'):
    c=Probe();c.r[18]=2;c.setword(26,0x400);c.setword(19,0);c.r[21]=1
    def before():
        if c.pc==sym['hsync_pulse']:
            c.pc=c.calls.pop();return False
        return bool(c.cs)
    c.before_step=before;c.run(sym[name],0);record(name,c)
    # Skip command + three address writes and the read path's dummy write.
    events=c.events[5 if name=='bumble_spi_line' else 4:]
    last=None;outs=[];ins=[]
    for kind,t in events:
        if kind=='out':
            if last is not None:outs.append(t-last)
            last=t
        elif last is not None:ins.append(t-last)
    payload[name]=dict(out_to_out=sorted(set(outs)),out_to_in=sorted(set(ins)))

# Sequential entry delays assume RET(4)+CALL(4). Flag a future relaxed caller.
seq={sym[n] for n in ('SpiRamSeqReadInto','SpiRamSeqReadEnd','SpiRamSeqWriteU8')}
for pc,(_,op,_,target) in c.code.items():
    if target in seq and op in ('call','rcall'):
        assert op=='call',('relaxed sequential caller requires audit',hex(pc))

summary={n:{k:([min(v),max(v)] if v else None) for k,v in row.items()} for n,row in results.items()}
report=dict(passed=True,cases=cases,required_out_spacing=18,required_read_latency=17,
    gaps_in_clocks=summary,raster_payload_clocks=payload,
    rom_sha256=hashlib.sha256((root/'default/MEGALEMM.uze').read_bytes()).hexdigest())
path=root/'default/assembly-hash-validation/spi-cadence.json'
path.parent.mkdir(exist_ok=True,parents=True);path.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
