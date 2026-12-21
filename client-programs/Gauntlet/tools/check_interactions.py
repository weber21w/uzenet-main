"""AVR pickup/chest dispatch against the unmodified C implementations."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/interactions-asm'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(out/'before/monsters.c').read_text();a=s.index('static void __attribute__((noinline,used)) BumpObject(');b=s.index('/* NES $a4db',a)
ref=s[a:b].replace('BumpObject(','BumpObjectReference(',1)
a=s.index('static void __attribute__((noinline)) CollectAt(');b=s.index('/* Return the obstruction',a)
ref+=s[a:b].replace('CollectAt(','CollectAtReference(',1)
(out/'interactions-reference.inc').write_text(ref)
mock=''
for name,target,regs in [('SpiRamReadU8','ReadModel',[0,*range(18,24),26,27,30,31]),
 ('ContactAt','ContactModel',[26,27])]:
    mock+=f'.global {name}\n{name}:\n'+''.join(f'push r{r}\n' for r in regs)+f'call {target}\n'+''.join(f'pop r{r}\n' for r in reversed(regs))+'ret\n'
s=(root/'video-init.S').read_text();a=s.index('.section .text.SpiReadByte0,');b=s.index('.section ',a+1)
mock+=s[a:b];(out/'mocks.S').write_text(mock)
elf=base+'/build/interactions-asm/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-I'+base+'/build/interactions-asm',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/interactions_test.c',base+'/interactions.S',base+'/build/interactions-asm/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],
 text=True,capture_output=True,timeout=180)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 204544\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=204544,bump_cases=73728,collect_cases=130816,
    all_object_and_kind_bytes=True,all_chest_flag_and_key_combinations=True,all_pickup_coordinate_pairs=True,
    ordered_calls=True,attack_counter_wrap=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
