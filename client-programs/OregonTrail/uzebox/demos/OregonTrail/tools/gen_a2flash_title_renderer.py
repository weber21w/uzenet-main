#!/usr/bin/env python3
"""Generate compact no-SPI codelets/data for the exact Disk-1 boot title."""
from pathlib import Path
import argparse
from gen_a2hgr_codelets import pixel_reg
STRIDE_WORDS=23
PAD_BYTES=40

def codelet(bank,raw):
    p=[pixel_reg(raw,bank,k) for k in range(7)]
    if bank==0:
        maplab='a2flash_map_bank1'; blo,bhi='r12','r13'
    else:
        maplab='a2flash_map_bank0'; blo,bhi='r10','r11'
    return [
        f'out VIDEO_PORT,{p[0]}','ld r17,X+','nop',f'out VIDEO_PORT,{p[1]}',
        f'ldi ZH,hi8({maplab})','mov ZL,r17','nop',f'out VIDEO_PORT,{p[2]}',
        'lpm r17,Z',f'out VIDEO_PORT,{p[3]}','mul r17,r21',f'add r0,{blo}',
        f'out VIDEO_PORT,{p[4]}',f'adc r1,{bhi}','movw ZL,r0','nop',
        f'out VIDEO_PORT,{p[5]}','dec r20','brne 1f','movw ZL,r8',
        f'1: out VIDEO_PORT,{p[6]}','nop','ijmp']

def bytes_as_asm(data):
    return ['    .byte '+','.join(f'0x{v:02x}' for v in data[i:i+16]) for i in range(0,len(data),16)]

def generate(src,out):
    data=src.read_bytes()
    if len(data)!=7680: raise SystemExit(f'expected 7680 exact HGR bytes, got {len(data)}')
    used=[]; maps=[]
    for bank in (0,1):
        vals=sorted({data[y*40+x] for y in range(192) for x in range(40) if (x&1)==bank})
        used.append(vals); idx={v:i for i,v in enumerate(vals)}
        maps.append(bytes(idx.get(v,0) for v in range(256)))
    lines=['/* AUTO-GENERATED from exact Disk-1 boot-title HGR. DO NOT EDIT. */',
           '.section .progmem.a2flash_title,"a",@progbits','.global a2flash_title_hgr','a2flash_title_hgr:']
    lines+=bytes_as_asm(data+bytes(PAD_BYTES))
    lines+=['','.balign 256','.global a2flash_map_bank0','a2flash_map_bank0:']+bytes_as_asm(maps[0])
    lines+=['','.balign 256','.global a2flash_map_bank1','a2flash_map_bank1:']+bytes_as_asm(maps[1])
    lines+=['','.section .text.a2flash_codelets,"ax",@progbits','.global a2flash_codelets_bank0','.global a2flash_codelets_bank1']
    for bank in (0,1):
        lines.append(f'a2flash_codelets_bank{bank}:')
        for raw in used[bank]:
            lab=f'a2flash_b{bank}_{raw:02x}'; lines.append(lab+':')
            lines += ['    '+x for x in codelet(bank,raw)]
            lines += [f'    .if (. - {lab}) != {STRIDE_WORDS*2}',f'    .error "A2FLASH codelet {bank}:{raw:02x} size"','    .endif']
        lines.append('')
    out.parent.mkdir(parents=True,exist_ok=True); out.write_text('\n'.join(lines)+'\n')
    print(out); print(f'exact title: {len(data)} bytes + {PAD_BYTES} lookahead')
    print(f'compact codelets: {len(used[0])}+{len(used[1])}={len(used[0])+len(used[1])}; codelet bytes={(len(used[0])+len(used[1]))*46}')

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('input'); ap.add_argument('output'); a=ap.parse_args()
    generate(Path(a.input),Path(a.output))
if __name__=='__main__': main()
