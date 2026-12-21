"""AVR damage equivalence, including immunity and generator edge cases."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/combat-asm'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(out/'before/monsters.c').read_text();a=s.index('static void Damage(');b=s.index('/* NES $b140',a)
(out/'combat-reference.inc').write_text(s[a:b].replace('static void Damage(','static void DamageReference(',1))
s=(root/'foreground.S').read_text();a=s.index('.section .text.GeneratorFamily,');b=s.index('.section ',a+1)
(out/'generator.S').write_text(s[a:b])
elf=base+'/build/combat-asm/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-I'+base+'/build/combat-asm',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/combat_test.c',base+'/combat-helpers.S',base+'/build/combat-asm/generator.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],
 text=True,capture_output=True,timeout=240)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 98304\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=98304,all_kind_bytes=True,all_health_bytes=True,
 boundary_damage=[0,1,2,3,126,127,128,255],ordered_effects=True,record_bytes=True,kill_counter_wrap=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
