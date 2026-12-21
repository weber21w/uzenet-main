"""Guarded actor/render subset swaps, including untouched fields and inverse."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/actor-dispatch';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(root/'foreground.S').read_text();s=s[s.index('.section .text.PlayerActorSwap,'):]
fields=[('player_px',0),('player_py',2),('player_health',4),('player_x',14),('player_invulnerable',21),('player_dirty',22),('player_class',28),('player_upgrades',29),('player_repellent',31),('player_pose',19),('player_exit',27)]
s+='\n.global other\n.set other,other_raw+1\n'
for name,offset in fields:s+=f'.global {name}\n.set {name},primary_raw+{offset+1}\n'
(out/'subset.S').write_text(s)
elf=base+'/build/actor-dispatch/subset.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',base+'/tests/player_subset_test.c',base+'/build/actor-dispatch/subset.S','-o',elf],check=True)
symbols=subprocess.check_output(['wsl.exe','--exec','avr-readelf','-sW',elf],text=True)
for row in symbols.splitlines():
 fields=row.split()
 if len(fields)>=8 and fields[3]=='FUNC' and fields[6]!='UND':
  assert not int(fields[1],16)&1,('Unaligned AVR function',fields[-1])
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned short)cases'],text=True,capture_output=True,timeout=90)
(out/'subset.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 8192\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,cases=8192,actor_bytes=13,render_bytes=9,untouched_fields_and_guards=True,double_swap_identity=True)
(out/'subset.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
