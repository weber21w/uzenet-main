"""Short AVR scan-result and wrapped occupancy-write regression."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/movement-spi';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
def section(source,name):
    start=source.index('.section .text.'+name+',');end=source.find('.section ',start+1)
    return source[start:end if end>=0 else len(source)]
source=(root/'actor-probes.S').read_text()
helper=source[source.index('.Lunlink_address:'):source.index('.size ObjectUnlink,')]
(out/'kernel.S').write_text('#include "nes-cache.h"\n'+section(source,'MoveMask')+helper+section(source,'Occupy')+
                          section(source,'PlayerBumpAt'))
# C mocks must preserve the kernel's stronger-than-C write ABI.
regs=[0,*range(18,25),26,27,30,31]
mock=''
for name,target in [('SpiRamWriteU8','WriteByte'),('SpiRamWriteU16','WriteWord')]:
    mock+=f'.global {name}\n{name}:\n'
    mock+=''.join(f'    push r{r}\n' for r in regs)+f'    call {target}\n'
    mock+=''.join(f'    pop r{r}\n' for r in regs[::-1])+'    ret\n'
(out/'mocks.S').write_text(mock)
reference=(root/'tests/reference/move_mask_scan.S').read_text().replace('s240_cache+768','s240_cache+NES_CACHE_HEADS').replace('-(s240_cache))','-(s240_cache+NES_CACHE_LINKS))')
(out/'reference.S').write_text('#include "nes-cache.h"\n'+reference)
elf=base+'/build/movement-spi/test.elf' 
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-I'+base,'-Os','-g',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/movement_spi_test.c',base+'/build/movement-spi/reference.S',
 base+'/build/movement-spi/kernel.S',base+'/build/movement-spi/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases, (unsigned short)expected, (unsigned short)actual'],
 text=True,capture_output=True,timeout=90)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 5312\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,scan_cases=4096,occupancy_cases=192,bump_dispatch_cases=1024,
            all_masked_coordinates=True,ordered_actor_lists=True,
            occupancy_seams=True,occupancy_y_256=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
