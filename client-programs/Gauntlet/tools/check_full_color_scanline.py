"""Compile and instruction-model the experimental mixed pixel loop.

This checks the linked AVR instructions, not a host imitation of the intended
algorithm. It is still NOT an emulator/hardware scanline integration test.
"""
import argparse,hashlib,json,random,re,subprocess
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k'

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--bounded',action='store_true')
    parser.add_argument('--fine',type=int,choices=range(8),default=0)
    parser.add_argument('--compact',action='store_true')
    options=parser.parse_args()
    assert options.bounded or not options.fine,'--fine requires --bounded'
    assert not options.compact or options.bounded
    OUT.mkdir(parents=True,exist_ok=True)
    def wsl(*args):
        return subprocess.check_output(['wsl.exe','--exec',*args],cwd=ROOT,text=True)
    name='bounded-scanline' if options.bounded else 'mixed-scanline'
    if options.fine:name+=f'-fine{options.fine}'
    if options.compact:name+='-compact'
    entry_name='fc_line_begin' if options.bounded else 'fc_dispatch'
    source='experiments/full-color/mixed-scanline.S'
    if options.bounded:
        from generate_full_color_line import generate
        source='build/full-color-256k/bounded-scanline.S'
        generate(ROOT/source,options.fine,options.compact)
    elf=f'build/full-color-256k/{name}.elf'
    wsl('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles',
        '-Wl,-Ttext=0x1000',f'-Wl,-e,{entry_name}',
        '-Iexperiments/full-color',source,'-o',elf)
    listing=wsl('avr-objdump','-d','-z',elf)
    (OUT/f'{name}.lst').write_text(listing)
    code={}
    for line in listing.splitlines():
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s+(\w+)\s*(.*)',line)
        if not m:continue
        addr,raw,op,args=m.groups();assert len(raw.split())==2
        target=re.search(r'; 0x([0-9a-f]+)',args)
        operands=args.split(';')[0].strip().replace(' ','').split(',')
        code[int(addr,16)]=(op,operands,int(target[1],16) if target else None)
    symbols=wsl('avr-nm',elf)
    entry=int(re.search(r'([0-9a-f]+) T '+entry_name+r'\b',symbols)[1],16)
    codec=(ROOT/'player_codec.h').read_text()
    seq=list(map(int,re.search(r'pair_sequence\[257\].*?=\{([^}]+)',codec)[1].split(',')))
    enc=list(map(int,re.search(r'pair_encode\[256\].*?=\{([^}]+)',codec)[1].split(',')))
    rng=random.Random(263)
    palette=[(i*17+3)&255 for i in range(16)]
    ram=bytearray(4096);flash=bytearray(65536)
    ram[0x400:0x501]=bytes(palette[i] for i in seq)
    pixels={}
    for row in range(8):
        for tile in range(128):
            # Includes every packed pair, notably LUT index 255 crossing a page.
            pairs=[(tile*4+j+row*37)&255 for j in range(4)]
            values=[palette[v] for b in pairs for v in (b>>4,b&15)]
            pixels[row,tile]=values
            if tile<64:
                at=0x600+row*256+tile*4
                ram[at:at+4]=bytes(enc[b] for b in pairs)
            else:
                at=0x4000+row*512+(tile-64)*4
                flash[at:at+4]=bytes(values[:4])
                flash[at+256:at+260]=bytes(values[4:])

    def run(row,tiles):
        r=[0]*32;c=tiles[0]>=64;t=False;zero=False;pc=entry;cycles=0;outputs=[];returns=[]
        r[17]=0 if options.bounded else 0xa5;r[22]=0x40+row*2;r[23]=6+row
        descriptor_base=0x522 if options.compact else 256
        r[27]=4;r[28]=descriptor_base&255;r[29]=descriptor_base>>8
        r[30]=(tiles[0]*4)&255;r[31]=r[22] if c else r[23]
        ram[descriptor_base:descriptor_base+len(tiles)]=bytes(tiles[1:]+[0])
        def reg(s):return int(s[1:])
        while options.bounded or len(outputs)<1+8*len(tiles):
            assert cycles<3000,'Line did not return'
            op,a,target=code[pc];pc+=2;cost=1
            if op in ('ld','lpm'):
                lo={'X':26,'Y':28,'Z':30}[a[1][0]];at=r[lo]+r[lo+1]*256
                value=(flash if op=='lpm' else ram)[at]
                if a[1].endswith('+'):
                    at=(at+1)&65535;r[lo]=at&255;r[lo+1]=at>>8
                r[reg(a[0])]=value;cost=3 if op=='lpm' else 2
            elif op=='out':outputs.append((cycles,r[reg(a[1])]))
            elif op=='mov':r[reg(a[0])]=r[reg(a[1])]
            elif op=='movw':
                d,s=map(reg,a);r[d:d+2]=r[s:s+2]
            elif op=='ldi':r[reg(a[0])]=int(a[1],0)
            elif op in ('lsl','add'):
                d=reg(a[0]);assert op=='lsl' or a[0]==a[1]
                v=r[d]*2;c=v>255;r[d]=v&255
            elif op=='subi':
                d=reg(a[0]);v=r[d]-int(a[1],0);c=v<0;r[d]=v&255
            elif op=='adiw':
                d=reg(a[0]);v=r[d]+r[d+1]*256+int(a[1],0)
                c=v>65535;v&=65535;zero=v==0
                r[d]=v&255;r[d+1]=v>>8;cost=2
            elif op=='inc':d=reg(a[0]);r[d]=(r[d]+1)&255
            elif op=='dec':d=reg(a[0]);r[d]=(r[d]-1)&255;zero=r[d]==0
            elif op=='brne':
                if not zero:pc=target;cost=2
            elif op=='andi':d=reg(a[0]);r[d]&=int(a[1],0)
            elif op=='bst':t=bool(r[reg(a[0])]&(1<<int(a[1])))
            elif op=='sbrs':
                if r[reg(a[0])]&(1<<int(a[1])):pc+=2;cost=2
            elif op in ('brcs','brcc'):
                if c==(op=='brcs'):pc=target;cost=2
            elif op in ('brts','brtc'):
                if t==(op=='brts'):pc=target;cost=2
            elif op=='rjmp':pc=target;cost=2
            elif op=='rcall':returns.append(pc);pc=target;cost=3
            elif op=='ret':
                assert options.bounded
                if returns:pc=returns.pop();cost=4
                else:
                    cycles+=4
                    break
            else:assert op=='nop',op
            cycles+=cost
        visible=sum((pixels[row,t] for t in tiles),[])
        if options.bounded:visible=visible[options.fine:options.fine+240]
        expected=([0] if options.bounded else [0xa5])+visible
        if options.bounded:expected+=[0]
        assert [v for _,v in outputs]==expected,(row,tiles,outputs)
        assert outputs[1][0]-outputs[0][0]==(48 if options.compact and options.fine else 6*(options.fine+1))
        assert all(b[0]-a[0]==6 for a,b in zip(outputs[1:],outputs[2:])),(row,tiles,outputs)
        if options.bounded:
            assert outputs[1][0]==48 and outputs[-1][0]==1488
            assert cycles==1493,cycles
            extra=bool(options.fine and options.fine >= (1 if tiles[30]>=64 else 2))
            assert r[28]+r[29]*256==descriptor_base+30+extra,'Unexpected descriptor reads'
        return len(visible)

    count=0;tested_pixels=0
    for row in range(8):
        if options.bounded:
            for first in range(128):
                # Force both extremes, homogeneous lines and mixed paths.
                for tiles in ([first]*30,[first,0,63,64,127]*6,
                              [first]+[rng.randrange(128) for _ in range(29)]):
                    if options.fine:tiles=tiles+[first]
                    tested_pixels+=run(row,tiles);count+=1
            continue
        # Exhaustive descriptor transitions on row zero; all slots and both
        # path types on every remaining row, plus full-width randomized lines.
        cases=([a,b] for a in range(128) for b in range(128)) if row==0 else (
            [a,b] for a in range(128) for b in (0,63,64,127))
        for tiles in cases:tested_pixels+=run(row,tiles);count+=1
        for _ in range(32):
            tested_pixels+=run(row,[rng.randrange(128) for _ in range(30)]);count+=1
    report=dict(passed=True,cases=count,pixels=tested_pixels,pixel_period_cycles=6,
        loop_code_bytes=len(code)*2,ram_slots=64,flash_slots=64,
        flash_bank_bytes=4096,flash_tile_payload_bytes=64,
        bounded_line=options.bounded,fine_x=options.fine,compact=options.compact,
        line_call_cycles_excluding_call=1493 if options.bounded else None,
        first_visible_cycle=48 if options.bounded else None,
        trailing_black_cycle=1488 if options.bounded else None,
        head_stack_bytes=2 if options.compact and options.fine else 0,
        scope='Linked-instruction host model; no sync, HUD, audio or game integration',
        normal_uze_sha256=hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest())
    (OUT/f'{name}-check.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()

