"""AVR object-removal effect equivalence, coordinates and redraw ordering."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/object-erase-asm'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(out/'before/monsters.c').read_text();a=s.index('static void EraseObject(');b=s.index('static void __attribute__((noinline)) EraseDoor',a)
(out/'object-erase-reference.inc').write_text(s[a:b].replace('static void EraseObject(','static void EraseObjectReference(',1))
mock=''
for name,target,regs in [('SpiRamReadU8','ReadModel',[0,*range(18,24),26,27,30,31]),
 ('SpiRamWriteFrom','WriteModel',[0,20,21,22,23,24,30,31]),
 ('SpiRamWriteU8','ByteModel',[0,*range(18,25),26,27,30,31])]:
    mock+=f'.global {name}\n{name}:\n'+''.join(f'push r{r}\n' for r in regs)+f'call {target}\n'+''.join(f'pop r{r}\n' for r in reversed(regs))
    if name=='SpiRamWriteFrom':mock+='clr r18\nclr r19\n'
    mock+='ret\n'
s=(root/'video-init.S').read_text()
for name in ['SpiReadByte0','SpiReadByte1','SpiWriteByte0']:
    a=s.index('.section .text.'+name+',');b=s.find('.section ',a+1);mock+=s[a:b if b>=0 else len(s)]
(out/'mocks.S').write_text(mock)
elf=base+'/build/object-erase-asm/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-I'+base+'/build/object-erase-asm',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/object_erase_test.c',base+'/object-erase.S',base+'/build/object-erase-asm/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],
 text=True,capture_output=True,timeout=240)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 196608\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=196608,all_slot_bytes=True,all_kind_bytes=True,
    all_sack_coordinate_pairs=True,ordered_layer_writes=True,zero_payload=True,wall_redraws=[0,1,2,3])
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
