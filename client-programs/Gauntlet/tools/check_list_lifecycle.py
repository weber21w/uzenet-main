"""Ordered relink, free-list and cache-transfer effects versus retained C."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/list-lifecycle';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
def section(file,name):
 s=(root/file).read_text();a=s.index('.section .text.'+name+',');b=s.find('.section ',a+1)
 return s[a:b if b>=0 else len(s)]
(out/'kernel.S').write_text('#include "nes-cache.h"\n'+''.join(section('actor-probes.S',n) for n in ['ObjectX','PlayerRelink','ObjectFree'])+
                          section('nes-cache.S','NesCache'))
mock=''
adapters=[('ObjectUnlink','UnlinkModel',[19,21]),('NesWriteSlow','WriteModel',[19,21]),
 ('SpiRamReadInto','ReadModel',[0,20,21,22,23,30,31]),
 ('SpiRamWriteFrom','BulkWriteModel',[0,20,21,22,23,30,31]),('NesCachePair','PairModel',[0])]
for name,target,regs in adapters:
 mock+=f'.global {name}\n{name}:\n'+''.join(f'    push r{r}\n' for r in regs)+f'    call {target}\n'
 mock+=''.join(f'    pop r{r}\n' for r in regs[::-1])+'    ret\n'
(out/'mocks.S').write_text(mock)
elf=base+'/build/list-lifecycle/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-I'+base,'-I'+base,'-Os','-g','-ffunction-sections',
 '-fdata-sections','-Wl,--gc-sections',base+'/tests/list_lifecycle_test.c',
 base+'/build/list-lifecycle/kernel.S',base+'/build/list-lifecycle/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned short)cases'],
 text=True,capture_output=True,timeout=90)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 8448\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,relink_cases=4096,free_cases=4096,cache_modes=256,
            slot_bytes=256,word_coordinate_edges=True,ordered_effects=True,
            callback_abis_preserved=True,free_head_read_after_unlink=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
