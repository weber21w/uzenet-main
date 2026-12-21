"""Verify compiled fixed-camera seam timing from an avr-objdump -dz listing."""
from pathlib import Path
import argparse,json,re

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('disassembly',type=Path)
    parser.add_argument('--output',type=Path,default=Path('build/scanline-investigation/wrap-cycle-proof.json'))
    args=parser.parse_args();instructions={};symbols={}
    for line in args.disassembly.read_text().splitlines():
        m=re.match(r'^([0-9a-f]+) <([^>]+)>:',line)
        if m:symbols[m[2]]=int(m[1],16)
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s+(\w+)\s*(.*)',line)
        if m:
            target=re.search(r'; 0x([0-9a-f]+)',m[4])
            instructions[int(m[1],16)]=(len(m[2].split()),m[3],m[4].split(';')[0].strip(),int(target[1],16) if target else None)
    results=[]
    for mask in range(16):
        pc=symbols['s240_wrap_pair_dispatch_63'];cycles=0;branch=0;pixels=[];spi=[]
        while True:
            size,op,arg,target=instructions[pc];following=pc+size
            if op=='out' and arg.startswith('0x08,'):pixels.append(cycles)
            if op=='out' and arg.startswith('0x2e,'):spi.append(cycles)
            if pc==symbols['s240_pair_dispatch']:break
            if op=='brcs':
                take=not(mask&(1<<branch));branch+=1
                pc=target if take else following;cycles+=2 if take else 1;continue
            if op=='rjmp':pc=target;cycles+=2;continue
            assert op in ('out','in','ld','ldd','ldi','mov','movw','inc','cpi','nop','sbi','cbi','adiw'),op
            cycles+=2 if op in ('ld','ldd','sbi','cbi','adiw') else 1;pc=following
        assert branch==4 and len(pixels)==33,(mask,branch,len(pixels))
        assert all(b-a==6 for a,b in zip(pixels,pixels[1:])),(mask,pixels)
        assert all(b-a>=17 for a,b in zip(spi,spi[1:])),(mask,spi)
        results.append(dict(mask=mask,pixels=len(pixels),cycles=cycles,spi_write_cycles=spi))
    args.output.write_text(json.dumps({'passed':True,'paths':results},indent=2)+'\n')
    print('16 paths: six-cycle pixels; every SPI write at least 17 cycles apart')

if __name__=='__main__':main()
