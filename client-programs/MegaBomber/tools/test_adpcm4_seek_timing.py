#!/usr/bin/env python3
"""Assemble and execute the old/new SPI seek schedule; no hardware required."""
from pathlib import Path
import random,re,subprocess,tempfile
R=Path(__file__).resolve().parents[1]
source=(R/'scanlineMixer/soundMixerSpiRamAdpcm4.s').read_text()
def macro(name):
    return re.search(r'^\.macro '+name+r'\b.*?^\.endm',source,re.M|re.S)[0]
before='''.macro SEEK_ACTUAL POS
    cbi SPIRAM_CS_IO,SPIRAM_CS_BIT
    ldi r17,0x03
    out SPDR_IO,r17
    ADPCM4_MUSIC_HEAD
    lds r19,\\POS+2
    out SPDR_IO,r19
    ADPCM4_MUSIC_TAIL
    ADPCM2_AUX_HEAD
    lds r19,\\POS+1
    out SPDR_IO,r19
    ADPCM2_AUX_TAIL
    nop
    lds r19,\\POS
    out SPDR_IO,r19
.endm'''
names=['spiram_adpcm_music_adpcm_state','spiram_adpcm_music_accumulator',
       'spiram_adpcm_sfx_adpcm_state','spiram_adpcm_sfx_accumulator']
addresses={name:0x100+i for i,name in enumerate(names)}
def build(seek,directory,name):
    asm=directory/(name+'.s'); elf=directory/(name+'.elf'); binary=directory/(name+'.bin')
    definitions='\n'.join(f'.equ {key},{value}' for key,value in addresses.items())
    asm.write_text('.equ SPIRAM_CS_IO,2\n.equ SPIRAM_CS_BIT,4\n.equ SPDR_IO,47\n'
      '.equ MUSIC_PACKED_IO,30\n.equ SFX_PACKED_IO,42\n'+definitions+'\n'+
      '\n'.join(macro(n) for n in ('ADPCM4_MUSIC_HEAD','ADPCM4_MUSIC_TAIL','ADPCM2_AUX_HEAD','ADPCM2_AUX_TAIL'))+
      '\n'+seek+'\n.text\n.global seek_test\nseek_test:\nSEEK_ACTUAL 0x110\nret\n'+
      (R/'scanlineMixer/generated/spiram_adpcm4_music_lut.inc').read_text()+'\n'+
      (R/'scanlineMixer/generated/spiram_adpcm4_aux_lut.inc').read_text())
    subprocess.run(['avr-gcc','-mmcu=atmega644','-nostdlib','-Wl,-e,seek_test',str(asm),'-o',str(elf)],check=True)
    subprocess.run(['avr-objcopy','-O','binary',str(elf),str(binary)],check=True)
    listing=subprocess.check_output(['avr-objdump','-dz',str(elf)],text=True)
    symbols=subprocess.check_output(['avr-nm',str(elf)],text=True)
    start=int(re.search(r'^([0-9a-f]+) T seek_test$',symbols,re.M)[1],16)
    instructions=[]
    for address,op,args in re.findall(r'^[ \t]*([0-9a-f]+):[ \t]+(?:[0-9a-f]{2} )+[ \t]*(\w+)[ \t]*([^\n]*)',listing,re.M):
        if int(address,16)<start: continue
        instructions.append((op,[x.strip() for x in args.split(';')[0].split(',')]))
        if op=='ret': break
    return instructions,binary.read_bytes()

def execute(program,flash,seed):
    rng=random.Random(seed); regs=[rng.randrange(256) for _ in range(32)]
    memory={a:rng.randrange(256) for a in addresses.values()}
    memory[addresses[names[0]]]=rng.randrange(16)
    memory[addresses[names[2]]]=rng.randrange(90)
    memory.update({0x110+i:rng.randrange(256) for i in range(3)})
    io={30:rng.randrange(256),42:rng.randrange(256)}; carry=0; cycles=0; writes=[]
    def reg(x): return int(x[1:])
    def number(x): return int(x.split()[0],0)
    for op,a in program:
        if op=='ret': cycles+=4; break
        if op=='cbi': pass
        elif op=='ldi': regs[reg(a[0])]=number(a[1])
        elif op=='in': regs[reg(a[0])]=io[number(a[1])]
        elif op=='out':
            value=regs[reg(a[1])]; port=number(a[0]);io[port]=value
            if port==47: writes.append((cycles,value))
        elif op=='lds': regs[reg(a[0])]=memory[number(a[1])]
        elif op=='sts': memory[number(a[0])]=regs[reg(a[1])]
        elif op=='mov': regs[reg(a[0])]=regs[reg(a[1])]
        elif op=='movw':
            dst,src=map(reg,a); regs[dst:dst+2]=regs[src:src+2]
        elif op=='eor': regs[reg(a[0])]^=regs[reg(a[1])]
        elif op=='andi': regs[reg(a[0])]&=number(a[1])
        elif op=='swap':
            d=reg(a[0]);regs[d]=((regs[d]<<4)|(regs[d]>>4))&255
        elif op=='lsr':
            d=reg(a[0]);carry=regs[d]&1;regs[d]>>=1
        elif op in ('add','lsl'):
            d=reg(a[0]); value=regs[d]+(regs[reg(a[1])] if op=='add' else regs[d])
            carry=int(value>255);regs[d]=value&255
        elif op in ('subi','sbci'):
            d=reg(a[0]);value=regs[d]-number(a[1])-(carry if op=='sbci' else 0)
            carry=int(value<0);regs[d]=value&255
        elif op=='mul':
            value=regs[reg(a[0])]*regs[reg(a[1])];regs[0]=value&255;regs[1]=value>>8;carry=value>>15
        elif op=='lpm':
            z=regs[30]|regs[31]<<8;regs[reg(a[0])]=flash[z]
            if a[1]=='Z+': z+=1;regs[30]=z&255;regs[31]=z>>8
        elif op!='nop': raise AssertionError(op)
        cycles+={'cbi':2,'lds':2,'sts':2,'mul':2,'lpm':3}.get(op,1)
    return regs,memory,io,carry,cycles,writes

with tempfile.TemporaryDirectory(prefix='mb-spi-seek-') as tmp:
    old,old_flash=build(before,Path(tmp),'before'); new,new_flash=build(macro('SEEK_ACTUAL'),Path(tmp),'after')
    for seed in range(1000):
        a=execute(old,old_flash,seed);b=execute(new,new_flash,seed)
        assert a[:5]==b[:5],seed
        assert [v for _,v in a[5]]==[v for _,v in b[5]],seed
        gaps=lambda result:[y[0]-x[0] for x,y in zip(result[5],result[5][1:])]
        assert gaps(a)==[20,33,17] and gaps(b)==[20,28,22]
    print('PASS: assembled SPI write gaps 20/33/17 -> 20/28/22; seek duration unchanged; 1000 randomized decoder/address states identical')
