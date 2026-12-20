"""Execute the linked AVR output routine at full gain, including clipping."""
from pathlib import Path
import re, subprocess
root=Path(__file__).resolve().parents[1]
elf=str(root/'default/Amoebax.elf')
listing=subprocess.check_output(['avr-objdump','-dz',elf],text=True)
program={int(a,16):(len(raw.split()),op,args) for a,raw,op,args in
         re.findall(r'^[ \t]*([0-9a-f]+):[ \t]*((?:[0-9a-f]{2}[ \t]+)+)[ \t]*(\w+)[ \t]*([^\n]*)',listing,re.M)}
start=int(re.search(r'^([0-9a-f]+) <adpcm4_render_output_shared>:',listing,re.M)[1],16)
symbols=subprocess.check_output(['avr-nm',elf],text=True)
base=int(re.search(r'^([0-9a-f]+) B mb_mix$',symbols,re.M)[1],16)&0xffff

def output(music,fx,mvol,fvol):
    r=[0]*32; r[20]=music; r[21]=fx
    pc=start; carry=0; zero=False; result=None
    while True:
        size,op,args=program[pc]; pc+=size
        a=[v.strip() for v in args.split(';')[0].split(',')]
        reg=lambda v:int(v[1:])
        if op=='lds': r[reg(a[0])]={base+9:mvol,base+32:fvol}[int(a[1],0)]
        elif op=='mul':
            v=r[reg(a[0])]*r[reg(a[1])]; r[0]=v&255; r[1]=v>>8
        elif op=='mov': r[reg(a[0])]=r[reg(a[1])]
        elif op=='lsr':
            i=reg(a[0]); carry=r[i]&1; r[i]>>=1
        elif op in ('sub','subi','sbci','add','adc'):
            i=reg(a[0]); v=int(a[1],0) if op in ('subi','sbci') else r[reg(a[1])]
            n=r[i]+v+(carry if op=='adc' else 0) if op in ('add','adc') else r[i]-v-(carry if op=='sbci' else 0)
            carry=int(n>255 if op in ('add','adc') else n<0); r[i]=n&255
        elif op=='clr': r[reg(a[0])]=0
        elif op=='eor': r[reg(a[0])]^=r[reg(a[1])]
        elif op=='and':
            r[reg(a[0])]&=r[reg(a[1])]; zero=r[reg(a[0])]==0
        elif op=='tst': zero=r[reg(a[0])]==0
        elif op=='ldi': r[reg(a[0])]=int(a[1],0)
        elif op in ('breq','rjmp'):
            if op=='rjmp' or zero: pc=int(re.search(r'; 0x([0-9a-f]+)',args)[1],16)
        elif op=='sbrc':
            if not (r[reg(a[0])]&(1<<int(a[1]))): pc+=program[pc][0]
        elif op=='sts': result=r[reg(a[1])]
        elif op=='ret': return result
        else: raise AssertionError(op)

for mvol,fvol in ((255,224),(255,255)):
    for music in range(256):
        for fx in range(256):
            expected=max(0,min(255,128+(music*mvol>>8)-mvol//2+(fx*fvol>>8)-fvol//2))
            assert output(music,fx,mvol,fvol)==expected
print('ADPCM full-gain output: 131072 sample pairs saturate without rollover')
