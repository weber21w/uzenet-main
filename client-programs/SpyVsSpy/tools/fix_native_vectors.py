#!/usr/bin/env python3
"""Restore full-width CRT vector JMPs after AVR link relaxation.

The linker's RJMP/NOP substitution preserves addresses but reduces interrupt
entry by one cycle. Restore JMP encoding in the host ELF before packaging;
all symbols/sections and every nonvector byte remain unchanged. This is a
build step, never runtime flash access.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
from rom import ROOT,write_if_changed


def main(args):
    p=Path(args.elf);raw=p.read_bytes();data=bytearray(raw)
    assert data[:7]==b'\x7fELF\x01\x01\x01'
    symbols={v[2]:int(v[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(p)],text=True).splitlines() if len(v:=line.split())==3}
    stop=symbols['spy_m13_vectors_end'];assert symbols['__vectors']==0 and stop==0x70
    shoff=struct.unpack_from('<I',data,32)[0];entsize,count,names=struct.unpack_from('<HHH',data,46)
    sections=[struct.unpack_from('<10I',data,shoff+i*entsize) for i in range(count)]
    strings=sections[names];strings=data[strings[4]:strings[4]+strings[5]]
    text=next(s for s in sections if strings[s[0]:].split(b'\0',1)[0]==b'.text');assert text[3]==0
    offset=text[4];rows=[]
    for address in range(0,stop,4):
        at=offset+address;op,pad=struct.unpack_from('<HH',data,at)
        if op==0x940c:continue
        assert op&0xf000==0xc000 and pad==0,(hex(address),hex(op),hex(pad))
        delta=op&4095;delta=delta-4096 if delta&2048 else delta
        target=address//2+1+delta;assert 0<=target<32768
        struct.pack_into('<HH',data,at,0x940c,target)
        rows.append(dict(address=address,target_word=target,original=raw[at:at+4].hex(),restored=data[at:at+4].hex()))
    assert data[:offset]==raw[:offset] and data[offset+stop:]==raw[offset+stop:]
    if data!=raw:p.write_bytes(data)
    report=Path(getattr(args,'report',None) or ROOT/'data/native/live-native/vectors.json')
    if rows or not report.exists() or json.loads(report.read_text()).get("output_elf_sha256")!=sha256(data).hexdigest():
        write_if_changed(report,json.dumps(dict(passed=True,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
            input_elf_sha256=sha256(raw).hexdigest(),output_elf_sha256=sha256(data).hexdigest(),
            vector_count=stop//4,restored=rows,nonvector_bytes_unchanged=True),indent=2)+'\n')
    print('Preserved calibrated CRT vectors:',len(rows),'JMP encodings restored')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('elf');p.add_argument('--avr-prefix',default='avr-');p.add_argument('--report');main(p.parse_args())
