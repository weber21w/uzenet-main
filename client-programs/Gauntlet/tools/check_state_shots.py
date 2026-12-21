"""AVR storage ordering, cursor bounds, wrapped lobs and six-shot writes."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/state-shots-asm'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
mock=''
for name,target,regs in [('SpiRamReadInto','ReadModel',[0,20,21,22,23,30,31]),
                         ('SpiRamWriteFrom','WriteModel',[0,20,21,22,23,30,31]),
                         ('SpiRamWriteU8','ByteModel',[0,*range(18,25),26,27,30,31])]:
    mock+=f'.global {name}\n{name}:\n'+''.join(f'push r{r}\n' for r in regs)+f'call {target}\n'+''.join(f'pop r{r}\n' for r in reversed(regs))+'ret\n'
s=(root/'video-init.S').read_text()
for name in ['SpiWriteSmall1','SpiWriteByte1']:
    a=s.index('.section .text.'+name+',');b=s.find('.section ',a+1);mock+=s[a:b if b>=0 else len(s)]
(out/'mocks.S').write_text(mock)
elf=base+'/build/state-shots-asm/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fno-toplevel-reorder','-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',base+'/tests/state_shots_test.c',base+'/game-state.S',base+'/build/state-shots-asm/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n",(unsigned char)passed,(unsigned short)failure,(unsigned short)cases'],text=True,capture_output=True,timeout=120)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode();assert re.search(r'RESULT 1 0 5888\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,cases=5888,serializer_modes=256,fireball_cases=4096,lob_write_cases=1536,ordered_spi=True,all_byte_slots=True,flash_cursor_page_crossing=True,all_field_length_codes=True)
(out/'test.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
