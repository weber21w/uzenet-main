"""Build the materialized source snapshot; AVR GCC7.3.0, Python3, POSIX host.

The input UZE already contains every asset. Only the generated UZE is needed
at runtime. Use --avr-bin for an AVR toolchain outside PATH.
"""
import argparse,hashlib,json,os,re,shutil,subprocess,sys
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--avr-bin');p.add_argument('--output',default='build');p.add_argument('--uze',default='default/PRAGE.UZE');a=p.parse_args()
    root=Path(__file__).resolve().parent;out=(root/a.output).resolve();out.mkdir(parents=True,exist_ok=True)
    compiler=Path(a.avr_bin).resolve()if a.avr_bin else Path(shutil.which('avr-gcc')or'/missing/avr-gcc').parent
    def tool(name,*args):return subprocess.check_output([str(compiler/name),*map(str,args)],text=True,stderr=subprocess.STDOUT)
    assert tool('avr-gcc','-dumpversion').strip()=='7.3.0','Use AVR GCC7.3.0 for the recorded firmware hash'
    plan=json.loads((root/'compile.json').read_text());flags=[s.replace('{ROOT}',str(root))for s in plan['flags']]
    # Work from the retained materialized inputs. No patching or ROM extraction
    # runs here. Preserve fixed-width timing calls in the same assembly files.
    objects=[]
    for rel in plan['sources']:
        source=root/rel;obj=out/(source.stem+('-asm'if source.name=='bus.S'else'')+'.o');objects.append(obj)
        extra=['-x','assembler-with-cpp']if source.suffix.lower()=='.s'else['-std=gnu99']
        if source.name=='game.c':extra+=['-fno-tree-forwprop']
        if source.suffix.lower()=='.s'and source.name not in ('combat.S','network_core.S','bus.S'):
            assembly=tool('avr-gcc',*flags,'-x','assembler-with-cpp','-E',source)
            assembly=re.sub(r'(?m)^(\s*)(jmp|call)\s+([^;\n]+)',lambda m:m[1]+'.word '+('0x940c'if m[2]=='jmp'else'0x940e')+',pm('+m[3].strip()+')',assembly)
            safe=out/(source.stem+'-fixed.s');safe.write_text(assembly)
            tool('avr-gcc',*flags,'-x','assembler','-c',safe,'-o',obj)
        else:tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
    sys.path.insert(0,str(root/'tools'));from primalrage_stack import assembler_prefix
    stack=assembler_prefix(compiler,out,root);elf=out/'PRAGE.elf'
    link_flags=[('-B'+str(stack)+'/')if s=='{STACK}'else s.replace('{ROOT}',str(root))for s in plan['link_flags']]
    tool('avr-gcc',*link_flags,*objects,'-o',elf)
    binary=out/'PRAGE.bin';tool('avr-objcopy','-O','binary','-R','.eeprom',elf,binary)
    (out/'PRAGE.sym').write_text(tool('avr-nm','-n','-S',elf))
    (out/'PRAGE.lss').write_text(tool('avr-objdump','-d',elf))
    digest=hashlib.sha256(binary.read_bytes()).hexdigest()
    assert digest==plan['firmware_sha256'],('Rebuilt firmware differs',digest,plan['firmware_sha256'])
    image=(root/a.uze).read_bytes();assert image[512:512+binary.stat().st_size]==binary.read_bytes()
    # The byte-identical application and original padded dependency/header
    # produce the same one-file release; no external runtime DAT is written.
    target=out/'PRAGE.UZE';target.write_bytes(image)
    report=dict(passed=True,firmware_sha256=digest,rom_sha256=hashlib.sha256(image).hexdigest(),flash_bytes=binary.stat().st_size)
    (out/'rebuild-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
if __name__=='__main__':main()
