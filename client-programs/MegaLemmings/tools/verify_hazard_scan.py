#!/usr/bin/env python3
"""Compare the linked hazard chunk worker against the previous scalar loop."""
import copy, hashlib, json, random
from pathlib import Path
from avr_model import AVR

root=Path(__file__).resolve().parents[1]
out=root/'default/assembly-hazard-prep-validation'
sym={v[-1]:int(v[0],16)&65535 for line in (root/'default/network-validation/MEGALEMM.sym').read_text().splitlines() if len(v:=line.split())==3}
template=AVR(None);rng=random.Random(105);cases=0;cycles=[];peak=0

def check(pair,rx,n,sx,kind,used,count,address,overflow=0,pointer=0x700):
    global cases,peak
    cpu=copy.copy(template);cpu.mem=bytearray(65536);cpu.r=[(i*17+11)&255 for i in range(32)];cpu.r[1]=0
    cpu.calls=[0];cpu.stack=[];cpu.cycles=cpu.c=cpu.z=cpu.t=cpu.s=0
    cpu.mem[pointer:pointer+25]=bytes(rng.randrange(256) for _ in range(25))
    cpu.mem[pointer+16:pointer+25]=bytes([count&255,count>>8,address&255,address>>8,used,overflow,kind,rng.randrange(256),rng.randrange(256)])
    expected=cpu.mem.copy();spi={};expected_spi={};traffic=[];expected_traffic=[]
    for j in range(n):
        px=rx+j
        raw=(pair>>(8*(px//4)))&255 if px<8 else 0
        t=(raw>>(6-2*(px&3)))&3
        if t==3:t=0
        base=pointer
        if t==expected[base+22]:
            if t:expected[base+24]=(expected[base+24]+1)&255
        else:
            old=expected[base+22]
            if old:
                total=int.from_bytes(expected[base+16:base+18],'little')
                if total>=497:expected[base+21]=1
                else:
                    slot=expected[base+20]
                    expected[base+slot*2]=expected[base+23]|(128 if old==2 else 0)
                    expected[base+slot*2+1]=expected[base+24]
                    expected[base+16:base+18]=(total+1).to_bytes(2,'little')
                    expected[base+20]=slot+1
                    if slot==7:
                        addr=int.from_bytes(expected[base+18:base+20],'little')
                        for i in range(16):expected_spi[(1,(addr+i)&65535)]=expected[base+i]
                        expected_traffic.append((1,addr,bytes(expected[base:base+16])))
                        expected[base+18:base+20]=((addr+16)&65535).to_bytes(2,'little')
                        expected[base+20]=0
            expected[base+22]=t
            if t:expected[base+23]=(sx+j)&255;expected[base+24]=1
            else:expected[base+24]=0
    def hook():
        global peak
        peak=max(peak,len(cpu.stack)+2*(len(cpu.calls)-1))
        if cpu.pc!=sym['SpiRamWriteFrom']:return False
        assert cpu.r[1]==0
        bank,addr,src,length=cpu.r[24],cpu.word(22),cpu.word(20),cpu.word(18)
        assert (bank,src,length)==(1,pointer,16)
        data=bytes(cpu.mem[src:src+length]);traffic.append((bank,addr,data))
        for i,v in enumerate(data):spi[(bank,(addr+i)&65535)]=v
        for r in [0,*range(18,28),30,31]:cpu.r[r]=(r*29+83)&255
        cpu.pc=cpu.calls.pop();cpu.cycles+=4
        return False
    cpu.before_step=hook
    cpu.setword(24,pointer);cpu.setword(22,pair);cpu.r[20]=rx;cpu.r[18]=n;cpu.r[16]=sx
    before=cpu.r.copy();cpu.run(sym['World_HazardScanChunk'],0)
    assert cpu.mem==expected,(pair,rx,n,sx,kind,used,count,address)
    assert spi==expected_spi and traffic==expected_traffic
    assert all(cpu.r[r]==before[r] for r in [1,*range(2,18),28,29])
    assert not cpu.stack and not cpu.calls
    cases+=1;cycles.append(cpu.cycles)

# Every possible two-byte trigger pair, through both byte halves and all
# batching positions/capacity boundaries. No decoder pattern is sampled out.
for pair in range(65536):
    check(pair,0,8,0,pair%3,(pair>>2)&7,(0,495,496,497)[(pair>>5)&3],0xfbdE)
for rx in range(8):
    for n in range(9-rx):
        for pair in (0,65535,0x5555,0xaaaa,0x3333,0xcccc,0x1be4,0xe41b):
            for kind in range(3):check(pair,rx,n,96-n,kind,7,496,0xfff8,pointer=0x7f9)
for _ in range(4096):
    rx=rng.randrange(8);n=rng.randrange(9-rx);pair=rng.randrange(65536)
    if rng.randrange(4)==0:pair=0;n=rng.randrange(97)
    check(pair,rx,n,rng.randrange(256),rng.randrange(3),rng.randrange(8),
          rng.choice((0,1,255,256,494,495,496,497,498,65535)),rng.randrange(65536),rng.choice((0,1,255)))
report=dict(passed=True,cases=cases,all_65536_packed_pairs=True,
            cycles_excluding_spi=[min(cycles),max(cycles)],
            own_stack_peak_including_nested_return=peak,saved_register_bytes=6,local_frame_bytes=0,
            exact_memory_and_spi=True,abi_preserved=True,
            rom_sha256=hashlib.sha256((root/'default/MEGALEMM.uze').read_bytes()).hexdigest())
(out/'hazard-scan.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
