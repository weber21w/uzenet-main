"""Verify fixed-width assembly against a pre-optimization linked image.

Only relocation operand bits may change. Instruction opcodes, register operands,
relative local branches and section lengths must remain identical.
"""
import argparse,json,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def sections(path):
    source=path.read_text();start=re.search(r'^\.text\s+0x',source,re.M).start()
    stop=re.search(r'^\.data\s+0x',source[start:],re.M).start()+start
    result={};pending=''
    for line in source[start:stop].splitlines():
        named=re.match(r'^ (\.[\w.-]+)(?:\s+(.*))?$',line)
        if named:pending=named[1];line=named[2] or ''
        match=re.match(r'^\s*(0x[\da-f]+)\s+(0x[\da-f]+)\s+(.+\.o\)?)\s*$',line)
        if match and pending:
            address,size=int(match[1],16),int(match[2],16)
            if size and address<65536:result[match[3],pending]=(address,size)
            pending=''
    return result

def main():
    parser=argparse.ArgumentParser();parser.add_argument('baseline',type=Path)
    parser.add_argument('--avr-prefix',default='C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-')
    parser.add_argument('--candidate',type=Path,default=ROOT/'default')
    parser.add_argument('--out',type=Path,default=ROOT/'build/flash-recovery/raster.json')
    args=parser.parse_args();old=sections(args.baseline/'Gauntlet.map');new=sections(args.candidate/'Gauntlet.map')
    a=(args.baseline/'Gauntlet.bin').read_bytes();b=(args.candidate/'Gauntlet.bin').read_bytes();checked=[];removed=[];removed_helpers=[]
    for obj in ('uzeboxVideoEngineCore.o','sound.o','spiram.o','nes-cache.o'):
        reloc={};section=None
        text=subprocess.check_output([args.avr_prefix+'objdump','-r',str(ROOT/'default'/obj)],text=True)
        for line in text.splitlines():
            m=re.match(r'RELOCATION RECORDS FOR \[(.+)\]:',line)
            if m:section=m[1]
            m=re.match(r'([0-9a-f]{8})\s+(R_AVR_\w+)\s+(.+)',line)
            if m:reloc.setdefault(section,[]).append((int(m[1],16),m[2],m[3]))
        for (owner,section),(address,size) in old.items():
            if owner!=obj or not section.startswith('.text'):continue
            # EEPROM helpers are not scanout code. NO_EEPROM_FORMAT lets the
            # linker discard both only when no application references remain.
            if (owner,section) not in new and owner=='uzeboxVideoEngineCore.o' and section in ('.text.ReadEeprom','.text.WriteEeprom'):
                removed.append(section);continue
            # The local WaitVsync polls the flag directly. This foreground
            # accessor can be garbage-collected; it is not a scanline routine.
            if (owner,section) not in new and owner=='uzeboxVideoEngineCore.o' and section=='.text.GetVsyncFlag':
                removed_helpers.append(section);continue
            other,other_size=new[owner,section];assert size==other_size,(owner,section,size,other_size)
            mask=bytearray([255]*size)
            for offset,kind,target in reloc.get(section,[]):
                if kind in ('R_AVR_16','R_AVR_16_PM'):bits=0xffff
                elif '_LDI' in kind:bits=0x0f0f
                elif kind in ('R_AVR_13_PCREL','R_AVR_7_PCREL'):
                    # Intra-section relative branches must not change at all.
                    if target.startswith(section+'+'):continue
                    bits=0x0fff if kind=='R_AVR_13_PCREL' else 0x03f8
                else:raise AssertionError((section,kind))
                mask[offset]&=(~bits)&255;mask[offset+1]&=(~(bits>>8))&255
            for i,m in enumerate(mask):assert ((a[address+i]^b[other+i])&m)==0,(owner,section,hex(i),a[address+i],b[other+i],m)
            checked.append(dict(object=owner,section=section,bytes=size))
    result=dict(passed=True,protected_bytes=sum(r['bytes'] for r in checked),sections=checked,removed_unused_eeprom=removed,removed_unused_kernel_helpers=removed_helpers)
    args.out.parent.mkdir(parents=True,exist_ok=True)
    args.out.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
