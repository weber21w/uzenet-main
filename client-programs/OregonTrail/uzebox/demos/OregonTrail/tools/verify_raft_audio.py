#!/usr/bin/env python3
"""Execute the linked AVR audio ISR paths, and check traced source queues."""
from pathlib import Path
import argparse
from functools import lru_cache
import json
import re
import struct
import subprocess
import tempfile
from build_raft_audio import queue,collision_player_queue
from emulator_session import symbol
symbol=lru_cache(None)(symbol)

ROOT=Path(__file__).resolve().parents[1]
ELF=ROOT/'default/raft-stage/stage.elf'

def instructions():
    text=subprocess.check_output(['avr-objdump','-d',str(ELF)],text=True)
    block=text.split('<update_sound>:\n',1)[1].split('\n\n',1)[0]
    code={}
    for line in block.splitlines():
        match=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*([a-z]+)\s*(.*)',line)
        assert match,line
        address,raw,op,args=match.groups()
        code[int(address,16)]=(len(raw.split()),op,args.split(';')[0].strip(),
                               int(line.split('; 0x')[1].split()[0],16) if '; 0x' in line else None)
    return code

def run(code, phase, active, remaining, event, high=False, uart=0):
    memory=bytearray(65536); registers=[(i*7+3)&255 for i in range(32)]; stack=[]
    registers[30]=phase; original=registers[:]; z=False; carry=0; cycles=0; sync=[]; pwm=None
    addr={name:symbol(ELF,name) for name in ('oregon_tone_phase_lo','oregon_tone_step_lo','oregon_tone_active',
                                          'oregon_sequence_remaining','oregon_sequence_pointer')}
    memory[addr['oregon_tone_active']]=active
    memory[addr['oregon_tone_phase_lo']+1]=128 if high else 0
    struct.pack_into('<H',memory,addr['oregon_sequence_remaining'],remaining)
    struct.pack_into('<H',memory,addr['oregon_sequence_pointer'],0x700)
    struct.pack_into('<HH',memory,0x700,*event)
    ring=symbol(ELF,'oregon_net_rx');head=symbol(ELF,'oregon_net_head');tail=symbol(ELF,'oregon_net_tail');fault=symbol(ELF,'oregon_net_fault')
    before_head=63 if uart==3 else 0
    memory[head]=before_head;memory[tail]=1 if uart==2 else 32
    error={4:16,5:8,6:4,7:28}.get(uart,0)
    memory[0xc0]=(128 if uart else 0)|error;memory[0xc6]=165
    pc=min(code)
    for _ in range(1000):
        size,op,args,target=code[pc]; pc+=size
        operands=[s.strip() for s in args.split(',')]
        reg=lambda s:int(s[1:])
        if op=='push': stack.append(registers[reg(args)]); cycles+=2
        elif op=='pop': registers[reg(args)]=stack.pop(); cycles+=2
        elif op=='mov': registers[reg(operands[0])]=registers[reg(operands[1])]; cycles+=1
        elif op=='ldi': registers[reg(operands[0])]=int(operands[1],0); cycles+=1
        elif op in ('dec','inc'):
            r=reg(args); registers[r]=(registers[r]+(-1 if op=='dec' else 1))&255; z=registers[r]==0; cycles+=1
        elif op in ('brne','breq'):
            take=not z if op=='brne' else z
            cycles+=2 if take else 1
            if take: pc=target
        elif op=='rjmp': pc=target; cycles+=2
        elif op in ('sbrc','sbrs'):
            cycles+=1
            if bool(registers[reg(operands[0])]&(1<<int(operands[1]))) == (op=='sbrs'):
                skip=code[pc][0]; pc+=skip; cycles+=skip//2
        elif op=='sbi': sync.append(cycles); cycles+=2
        elif op=='lds': registers[reg(operands[0])]=memory[int(operands[1],0)]; cycles+=2
        elif op=='sts':
            address=int(operands[0],0); value=registers[reg(operands[1])]; memory[address]=value; cycles+=2
            if address==0xb3: pwm=value
        elif op in ('add','adc'):
            r=reg(operands[0]); value=registers[r]+registers[reg(operands[1])]+(carry if op=='adc' else 0)
            carry=int(value>255); registers[r]=value&255; cycles+=1
        elif op in ('and','andi','ori'):
            r=reg(operands[0]); value=registers[reg(operands[1])] if op=='and' else int(operands[1],0)
            registers[r]=(registers[r]|value) if op=='ori' else (registers[r]&value); z=registers[r]==0; cycles+=1
        elif op in ('subi','sbci'):
            r=reg(operands[0]);value=registers[r]-int(operands[1],0)-(carry if op=='sbci' else 0)
            carry=int(value<0);registers[r]=value&255;z=registers[r]==0;cycles+=1
        elif op=='cp':
            a,b=map(reg,operands);z=registers[a]==registers[b];carry=int(registers[a]<registers[b]);cycles+=1
        elif op=='st':
            assert operands[0]=='Z';memory[registers[30]|registers[31]<<8]=registers[reg(operands[1])];cycles+=2
        elif op=='lsr': r=reg(args); carry=registers[r]&1; registers[r]>>=1; cycles+=1
        elif op=='sbiw':
            r=reg(operands[0]); value=((registers[r]|registers[r+1]<<8)-int(operands[1],0))&65535
            registers[r]=value&255; registers[r+1]=value>>8; z=value==0; cycles+=2
        elif op=='ld':
            assert operands[1]=='Z+'
            address=registers[30]|registers[31]<<8; registers[reg(operands[0])]=memory[address]
            address=(address+1)&65535; registers[30]=address&255; registers[31]=address>>8; cycles+=2
        elif op=='nop': cycles+=1
        elif op=='ret': cycles+=4; break
        else: raise AssertionError(op)
    else: raise AssertionError('ISR did not return')
    assert memory[fault]==int(uart==2 or bool(error)),(uart,memory[fault])
    assert memory[head]==(((before_head+1)&63) if uart in (1,3) else before_head)
    if uart in (1,2,3):assert memory[ring+before_head]==165
    assert cycles==(143 if phase in (0,4) else 144),(phase,remaining,cycles)
    assert sync==({0:[],1:[60],2:[127],4:[]}[phase])
    assert registers[:30]==original[:30], 'ISR clobbered a preserved register'
    assert pwm==((160 if high else 96) if active else 128)
    expected=event[1] if remaining==1 else max(0,remaining-1)
    assert struct.unpack_from('<H',memory,addr['oregon_sequence_remaining'])[0]==expected
    assert struct.unpack_from('<H',memory,addr['oregon_sequence_pointer'])[0]==0x700+(4 if remaining==1 else 0)
    if remaining==1:
        assert struct.unpack_from('<H',memory,addr['oregon_tone_step_lo'])[0]==event[0]
        assert memory[addr['oregon_tone_active']]==event[0]>>8

def main():
    global ELF
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--elf',type=Path,default=ELF)
    ELF=parser.parse_args().elf.resolve()
    code=instructions(); cases=0
    for phase in (0,1,2,4):
        for active in (0,1,255):
            for remaining in (0,1,2,255,256,65535):
                for event in ((0,0),(0,123),(1005,65535)):
                    for high in (False,True):
                        for uart in range(8):
                            run(code,phase,active,remaining,event,high,uart); cases+=1
    events,cycles=collision_player_queue()
    manifest=json.loads((ROOT/'data/generated/raft/audio_manifest.json').read_text())
    assert len(events)==168 and sum(s for _,s in events)==manifest['collision']['samples']==8323
    assert cycles==541025
    # Exercise the actual C deadline helper through wraparound and both halves.
    with tempfile.TemporaryDirectory() as temp:
        source=Path(temp)/'clock.c'; binary=Path(temp)/'clock'
        source.write_text('#include "raft_clock.h"\nint main(void){\n'
            'for(unsigned n=0;n<65536;n+=8191) for(long d=-32768;d<32768;d++)\n'
            '{ if(OregonRaftClockDue((uint16_t)(n+d),(uint16_t)n)!=(d>=0)) return 1; } return 0;}\n')
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-I',str(ROOT),str(source),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
    print(f'Raft audio: PASS ({cases} linked ISR paths, 144/143 clocks, exact SYNC edges; source sweep and C clock wrap)')

if __name__=='__main__': main()
