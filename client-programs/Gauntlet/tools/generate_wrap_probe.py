"""Cycle-counted seam proof at camera X=496..499, not a release renderer.

The 24-pixel guard is displayed while SPI seeks to byte six of this row.
Both background and composed RAM tiles must retain six cycles per pixel.
"""
from pathlib import Path
import re

root=Path(__file__).resolve().parents[1]
buffered=(root/'default/scroll240sprites/buffered.s').read_text()
original=(root/'default/scroll240sprites/generated.s').read_text()
regs=['r1','r15','r10','r21','r22','r23']
def phase(p):
    return buffered.split(f's240_pair_dispatch_{p}:',1)[1].split(f's240_pair_dispatch_{p+1}:',1)[0] if p<5 else buffered.split('s240_pair_dispatch_5:',1)[1].split('.global s240_head_',1)[0]

out=['/* Generated fixed-camera seam probe. */','.section .text']
for tile in (63,64,65,66):
    p=tile*2%6;a,b,c=[regs[(p+i)%6] for i in range(3)]
    body=phase(p)
    body=re.sub(r's240_(pair_dispatch|bg_loop|ram_loop)_(\d)',lambda m:f's240_wrap_{m[1]}_{tile if m[1]!="pair_dispatch" else tile+1}',body)
    if tile>=64:
        ram,bg=body.split(f's240_wrap_bg_loop_{tile}:',1)
        if tile==64:
            ram=ram.replace(f'in {a},S240_SPI\nnop\nout S240_SPI,r2',
                            'sbi _SFR_IO_ADDR(PORTA),4\nmov r18,r0')
            ram=ram.replace('ld r18,Y+\ncpi r18,64',
                            'cbi _SFR_IO_ADDR(PORTA),4\nout S240_SPI,r11')
            ram=ram.replace(f'in {b},S240_SPI\nout S240_SPI,r2', 'cpi r18,64')
            bg=bg.replace('ld r18,Y+', 'sbi _SFR_IO_ADDR(PORTA),4')
            bg=bg.replace('cpi r18,64\nnop','cbi _SFR_IO_ADDR(PORTA),4')
            bg=bg.replace(f'in {a},S240_SPI\nout S240_SPI,r2','mov r18,r0\nout S240_SPI,r11')
            bg=bg.replace(f'in {b},S240_SPI','cpi r18,64').replace('out S240_SPI,r2\nldi XH','ldi XH')
            # Preloaded tile 65 descriptor replaces this tile's normal Y read.
            # Advance Y later in the bridge while its SPI reads are idle.
        elif tile==65:
            ram=ram.replace(f'in {a},S240_SPI','nop').replace('out S240_SPI,r2','out S240_SPI,r7',1)
            bg=bg.replace(f'in {a},S240_SPI','nop').replace('out S240_SPI,r2','out S240_SPI,r7',1)
            # Read tile 66 without advancing the descriptor cursor yet.
            ram=ram.replace('ld r18,Y+','ldd r18,Y+1')
            bg=bg.replace('ld r18,Y+','ldd r18,Y+1')
            ram=ram.replace(f'in {b},S240_SPI\nout S240_SPI,r2','nop')
            bg=bg.replace(f'in {b},S240_SPI','nop').replace('out S240_SPI,r2\nldi XH','ldi XH')
        else:
            ram=ram.replace(f'in {a},S240_SPI\nnop','adiw YL,2')
            bg=bg.replace('cpi r18,64\nnop','adiw YL,3')
            # Advance Y over the two descriptors consumed without postincrement.
            # BG can do it before loading the following descriptor.
            bg=bg.replace('ld r18,Y+','ldd r18,Y+2')
            bg=bg.replace(f'in {a},S240_SPI','cpi r18,64')
            ram=ram.replace(f'in {b},S240_SPI','in XL,S240_SPI').replace(f'mov XL,{c}','nop')
            bg=bg.replace(f'in {b},S240_SPI\nmov XL,{c}','in XL,S240_SPI\nnop')
            body_end='s240_pair_dispatch'
            ram=ram.replace(f's240_wrap_pair_dispatch_{tile+1}',body_end)
            bg=bg.replace(f's240_wrap_pair_dispatch_{tile+1}',body_end)
        body=ram+f's240_wrap_bg_loop_{tile}:'+bg
    out += [f's240_wrap_pair_dispatch_{tile}:']
    if tile==65:out+=['out S240_SPI,r12']
    if tile==66:out+=['out S240_SPI,r6']
    out += [body]

heads=buffered[buffered.index('.global s240_head_bg_0'):]
heads=re.sub(r'\br(?:1|15|10|21|22|23)\b',lambda m:regs[(regs.index(m[0])+4)%6],heads)
heads=heads.replace('rjmp s240_pair_dispatch_2','rjmp s240_wrap_pair_dispatch_63')
heads=heads.replace('rjmp s240_pair_dispatch_1','rjmp s240_wrap_pair_dispatch_63')
out += [original[original.index('s240_bg_loop:'):original.index('.global s240_head_bg_0')],heads]
(root/'default/scroll240sprites/wrap-probe.s').write_text('\n'.join(out))

mixer=(root/'audio/2a03_prefetch.generated.s').read_text()
mixer=re.sub(r'in (r(?:1|15|10|21|22|23)),S240_SPI',lambda m:'in '+regs[(regs.index(m[1])+4)%6]+',S240_SPI',mixer)
mixer=mixer.replace('s240_hsync_prefetch','s240_hsync_wrap_probe').replace('.Lpf_','.Lwp_')
(root/'audio/2a03_wrap_probe.generated.s').write_text(mixer)
