#!/usr/bin/env python3
"""Original GBC code discovery and source-frame logic probes (host only)."""
import argparse
import re
from pathlib import Path
from gbc_port import ROOT,OUT,DEPS,source,write,digest,record

OPCODES=DEPS/'pyboy/core/opcodes.py'


def instructions(rom,bank,start,end):
    names={int(n,16):name for n,name in re.findall(r'^def .*?: # ([0-9A-F]{2,3}) (.*)$',OPCODES.read_text(),re.M)}
    pc=start
    while pc<end:
        offset=pc if pc<0x4000 else bank*0x4000+pc-0x4000
        op=rom[offset];name=names.get(op,'INVALID');length=1
        if op==0xcb:length=2;name=names[0x100+rom[offset+1]]
        elif op==0x10:length=2
        elif 'd16' in name or 'a16' in name:length=3
        elif any(t in name for t in ('d8','a8','r8')):length=2
        raw=rom[offset:offset+length]
        text=name
        if length==3:text=text.replace('d16',f'${int.from_bytes(raw[1:],"little"):04X}').replace('a16',f'${int.from_bytes(raw[1:],"little"):04X}')
        if length==2 and op!=0xcb:
            value=raw[1]
            text=text.replace('d8',f'${value:02X}').replace('a8',f'$FF{value:02X}')
            target=(pc+2+(value if value<128 else value-256))&65535
            text=text.replace('r8',f'${target:04X}' if op in (0x18,0x20,0x28,0x30,0x38) else str(value if value<128 else value-256))
        yield dict(bank=bank if pc>=0x4000 else 0,address=pc,rom_offset=offset,bytes=raw.hex(),instruction=text,length=length)
        pc+=length


def listing(bank,start,end):
    rows=list(instructions(source(),bank,start,end))
    return '\n'.join(f'{r["bank"]:02X}:{r["address"]:04X} {r["bytes"]:<8} {r["instruction"]}' for r in rows)+'\n'


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('bank',type=lambda x:int(x,0));p.add_argument('start',type=lambda x:int(x,0));p.add_argument('end',type=lambda x:int(x,0));a=p.parse_args()
    print(listing(a.bank,a.start,a.end),end='')
