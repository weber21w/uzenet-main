"""Linked AVR HUD pixel model: colors, edge timing and bitmap consumption."""
import json,random,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k'

def main():
    def wsl(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    elf='build/full-color-256k/hud-line.elf'
    wsl('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0x1000',
        '-Wl,-e,fc_hud_pixels','-Wl,--defsym,fc_hsync_pulse=0x3930',
        'experiments/full-color/hud-line.S','-o',elf)
    listing=wsl('avr-objdump','-d','-z',elf);code={}
    for line in listing.splitlines():
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s+(\w+)\s*(.*)',line)
        if not m:continue
        at,raw,op,args=m.groups()
        target=re.search(r'; 0x([0-9a-f]+)',args)
        code[int(at,16)]=(op,args.split(';')[0].strip().replace(' ','').split(','),int(target[1],16) if target else None)
    symbols=wsl('avr-nm',elf)
    entry=int(re.search(r'([0-9a-f]+) T fc_hud_pixels',symbols)[1],16)
    wrapper=int(re.search(r'([0-9a-f]+) T fc_hud_timed_line',symbols)[1],16)
    rng=random.Random(1495)
    patterns=[bytes([v])*30 for v in range(256)]+[bytes(rng.randrange(256) for _ in range(30)) for _ in range(128)]
    for data in patterns:
        r=[0]*32;r[28]=1;r[29]=5;ram=bytearray(4096);ram[0x501:0x520]=data+b'\xa5'
        pc=entry;cycles=0;c=False;zero=False;outputs=[]
        def reg(v):return int(v[1:])
        while True:
            assert cycles<1600
            op,a,target=code[pc];pc+=2;cost=1
            if op=='out':outputs.append((cycles,r[reg(a[1])]))
            elif op=='ldi':r[reg(a[0])]=int(a[1],0)
            elif op=='mov':r[reg(a[0])]=r[reg(a[1])]
            elif op=='ld':
                assert a[1]=='Y+'
                at=r[28]+r[29]*256;r[reg(a[0])]=ram[at];at+=1;r[28]=at&255;r[29]=at>>8;cost=2
            elif op=='dec':d=reg(a[0]);r[d]=(r[d]-1)&255;zero=r[d]==0
            elif op=='brne':
                if not zero:pc=target;cost=2
            elif op in ('lsl','add'):
                d=reg(a[0]);assert op=='lsl' or a[0]==a[1]
                v=r[d]*2;c=v>255;r[d]=v&255;zero=r[d]==0
            elif op=='sbc':
                assert a[0]==a[1];r[reg(a[0])]=255 if c else 0;zero=zero and not c
            elif op=='sbiw':
                d=reg(a[0]);v=r[d]+r[d+1]*256-int(a[1],0);r[d]=v&255;r[d+1]=v>>8;cost=2
            elif op=='ret':cycles+=4;break
            else:assert op=='nop',op
            cycles+=cost
        expected=[0]+[255 if b&(128>>bit) else 0 for b in data for bit in range(8)]+[0]
        assert [v for _,v in outputs]==expected
        assert outputs[1][0]==48 and outputs[-1][0]==1488
        assert all(b[0]-a[0]==6 for a,b in zip(outputs[1:],outputs[2:]))
        assert cycles==1495 and r[28]+r[29]*256==0x51f
    result=dict(passed=True,cases=len(patterns),visible_pixels=len(patterns)*240,
        pixel_routine_bytes=wrapper-entry,total_code_bytes=int(wsl('avr-size',elf).splitlines()[1].split()[0]),
        cycles=1495,first_visible_cycle=48,black_cycle=1488,
        scope='Linked instruction model, monochrome HUD pixels only')
    (OUT/'hud-check.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
