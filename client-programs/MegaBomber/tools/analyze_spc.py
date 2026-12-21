"""Inspect captured DSP key-on events and sample loop geometry."""
from pathlib import Path
from collections import Counter
import json, struct
R=Path(__file__).resolve().parents[1]

def trace(path):
    spc=(R/'data/music/spc'/f'{path.stem}.spc').read_bytes()
    regs=list(spc[0x10100:0x10180]); notes=[]; offs=[]
    for line in path.open():
        clock,reg,value=map(int,line.split(','))
        if reg>=128: continue
        regs[reg]=value
        if reg%16==7 and value==0 and not regs[reg-2]&128:
            offs.append((clock/1024000,reg//16))
        if reg==0x4c:
            for ch in range(8):
                if value>>ch&1:
                    p=16*ch
                    notes.append((clock/1024000,ch,regs[p+4],regs[p+2]+((regs[p+3]&63)<<8),
                                  max(abs(struct.unpack('b',bytes([regs[p]]))[0]),abs(struct.unpack('b',bytes([regs[p+1]]))[0]))))
        if reg==0x5c:
            for ch in range(8):
                if value>>ch&1: offs.append((clock/1024000,ch))
    return spc,notes,offs

def samples(spc,src):
    ram=spc[0x100:0x10100]; directory=spc[0x10100+0x5d]*256
    start,loop=struct.unpack_from('<HH',ram,directory+src*4)
    pos=start; blocks=0; looping=0; header=0
    while pos<65528 and blocks<4096:
        header=ram[pos]; blocks+=1
        if pos>=loop: looping+=16
        if header&1: break
        pos+=9
    return start,loop,blocks*16,looping,bool(header&2)

if __name__=='__main__':
    for p in sorted((R/'tools/spc_traces').glob('*.csv')):
        if not (R/'data/music/spc'/f'{p.stem}.spc').exists(): continue
        spc,notes,offs=trace(p)
        print(p.stem, 'seconds:',spc[0xa9:0xac], 'notes',len(notes),'voices',Counter(n[1] for n in notes))
        print('samples',[(s,samples(spc,s)) for s in sorted(set(n[2] for n in notes))])
        print('first',notes[:20])
        seq=[n[1:4] for n in notes]; pattern=seq[:32]
        print('intro repeats:',[(i,round(notes[i][0],3)) for i in range(32,len(seq)-32) if seq[i:i+32]==pattern][:8])
