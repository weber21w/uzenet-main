"""Ten-slot assembly pass against retained C, including dragon fractions."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/missing-gameplay'
s=(root/'monsters.c').read_text();a=s.index('static void __attribute__((noinline,optimize("tree-ter"))) FireballsTick(');b=s.index('\n#endif\n_Static_assert(LEVEL_OCCUPANCY',a)
(out/'fireballs-reference.inc').write_text(s[a:b].replace(' FireballsTick(', ' FireballsTickReference('))
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/');elf=base+'/build/missing-gameplay/fireball-tick.elf'
reports=[]
for tas in (0,1):
    image=elf.replace('.elf',f'-{tas}.elf')
    subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues',f'-DGAUNTLET_DEADLINE_YIELD={1-tas}',f'-DGAUNTLET_TAS_COMPAT={tas}',f'-DGAUNTLET_DIAGNOSTICS={tas}',base+'/tests/fireball_tick_test.c',base+'/fireball-tick.S','-o',image],check=True)
    p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',image,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n",(unsigned char)passed,(unsigned short)failure,(unsigned short)cases'],capture_output=True,text=True,timeout=60)
    (out/f'fireball-tick-{tas}.log').write_text(p.stdout+p.stderr);p.check_returncode()
    assert re.search(r'RESULT 1 0 2048\b',p.stdout),p.stdout+p.stderr
    reports.append(dict(tas=tas,cases=2048,diagnostics=tas))
r=dict(passed=True,modes=reports,all_ten_slots=True,dragon_fractional_movement=True,two_players=True,collision_and_damage=True)
(out/'fireball-tick.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
