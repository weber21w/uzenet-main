"""Ordered demon allocation and exhaustive signed-byte aiming comparisons."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/health-clock'
source=(out/'before/monsters.c').read_text();a=source.index('static u8 __attribute__((noinline)) DemonFire(')
b=source.index('\n#include "slime.inc"',a)
(out/'demon-reference.inc').write_text(source[a:b].replace('DemonFire(','ReferenceDemonFire(',1))
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/');elf=base+'/build/health-clock/demon-oracle.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/enemy_fire_test.c',base+'/enemy-fire.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],
 text=True,capture_output=True,timeout=90)
(out/'demon-oracle.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 135424\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=135424,signed_distance_pairs=65536,axis_and_diagonal=True,
 all_direction_and_kind_bytes=True,all_slot_occupancies=True,ordered_reads_and_writes=True,
 full_slots_still_consume_action=True,owner_byte_wrap=True)
(out/'demon-oracle.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
