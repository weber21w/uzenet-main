"""Execute the linked mixer's vertical-sync paths and count pulse cycles."""
from pathlib import Path
import re, subprocess, os
root = Path(__file__).resolve().parents[1]
listing = subprocess.check_output(['avr-objdump','-dz',str(root/'default'/os.environ.get('AX_TEST_ELF','Amoebax.elf'))],text=True)
start = int(re.search(r'^([0-9a-f]+) <update_sound>:',listing,re.M)[1],16)
program = {}
for address,raw,op,args in re.findall(r'^[ \t]*([0-9a-f]+):[ \t]*((?:[0-9a-f]{2}[ \t]+)+)[ \t]*(\w+)[ \t]*([^\n]*)',listing,re.M):
    program[int(address,16)] = (len(raw.split()),op,args)

# The dispatcher advances two words per scheduler entry. Test the linked
# table, where --relax previously shrank JMPs and caused recursive entry.
table=int(re.search(r'^([0-9a-f]+) <adpcm4_phase_table>:',listing,re.M)[1],16)
for slot,phase in enumerate((7,0,1,2,3,4,5,6)):
    address=table+slot*4
    assert program[address][:2]==(2,'nop')
    size,op,args=program[address+2]
    assert size==2 and op=='rjmp'
    target=int(re.search(r'; 0x([0-9a-f]+)',args)[1],16)
    expected=int(re.search(r'^([0-9a-f]+) <adpcm4_phase%d>:'%phase,listing,re.M)[1],16)
    assert target==expected

def run(phase):
    registers=[0]*32; registers[30]=phase
    stack=[]; calls=[]; cycles=0; edges=[]; pc=start; zero=False; carry=0
    for _ in range(1000):
        size,op,args=program[pc]; pc+=size
        operands=[x.strip() for x in args.split(';')[0].split(',')]
        reg=lambda x:int(x[1:])
        if op=='push': stack.append(registers[reg(operands[0])]); cycles+=2
        elif op=='pop': registers[reg(operands[0])]=stack.pop(); cycles+=2
        elif op=='eor':
            registers[reg(operands[0])]^=registers[reg(operands[1])]; cycles+=1
        elif op=='lds': registers[reg(operands[0])]=0; cycles+=2
        elif op=='mov': registers[reg(operands[0])]=registers[reg(operands[1])];cycles+=1
        elif op=='andi': registers[reg(operands[0])]&=int(operands[1],0);cycles+=1
        elif op in ('subi','sbci'):
            r=reg(operands[0]);n=registers[r]-int(operands[1],0)-(carry if op=='sbci' else 0)
            registers[r]=n&255;carry=int(n<0);cycles+=1
        elif op=='inc':
            r=reg(operands[0]);registers[r]=(registers[r]+1)&255;cycles+=1
        elif op=='rcall':
            calls.append(pc);pc=int(re.search(r'; 0x([0-9a-f]+)',args)[1],16);cycles+=3
        elif op in ('sbrc','sbrs'):
            bit=bool(registers[reg(operands[0])] & (1<<int(operands[1])))
            skip=(not bit) if op=='sbrc' else bit
            if skip:
                skipped=program[pc][0]; pc+=skipped; cycles+=1+skipped//2
            else: cycles+=1
        elif op in ('rjmp','brne'):
            taken=op=='rjmp' or not zero
            if taken: pc=int(re.search(r'; 0x([0-9a-f]+)',args)[1],16)
            cycles+=2 if taken else 1
        elif op=='ldi': registers[reg(operands[0])]=int(operands[1],0); cycles+=1
        elif op=='dec':
            r=reg(operands[0]); registers[r]=(registers[r]-1)&255
            zero=registers[r]==0; cycles+=1
        elif op=='nop': cycles+=1
        elif op=='sbi': cycles+=2; edges.append(cycles)
        elif op=='ret':
            if calls: pc=calls.pop();cycles+=4;continue
            assert not stack
            return edges,cycles+4
        else: raise AssertionError('Unexpected vertical-sync instruction: '+op)
    raise AssertionError('Vertical-sync path did not return')

edges,_=run(1)
assert edges==[62], edges
# Six caller cycles between CBI completion and mixer entry produce the
# shared kernel's required 68-cycle pre/post-equalization low pulse.
assert 6+edges[0]==68
assert run(4)[0]==[]  # Timer1 COMPB owns the serration pulse edge.
print('ADPCM linked dispatch: eight fixed-width entries; vertical sync: correct 68-cycle pulse')
