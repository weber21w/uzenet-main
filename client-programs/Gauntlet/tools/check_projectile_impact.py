"""Original-rule dispatch: AVR assembly versus the retained C translation."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/missing-gameplay'
s=(root/'projectile-impact.inc').read_text();a=s.index('static u8 __attribute__((noinline,used)) ProjectileImpact');b=s.index('\n#endif',a)
(out/'impact-reference.inc').write_text(s[a:b].replace('ProjectileImpact(','ProjectileImpactReference('))
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/');elf=base+'/build/missing-gameplay/impact.elf'
assembly=(root/'projectile-impact.S').read_text();assembly='#include "../../nes-cache.h"\n'+assembly[assembly.index('.section .text.ProjectileImpact'):assembly.rindex('#endif')]
(out/'impact-kernel.S').write_text(assembly)
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues','-DGAUNTLET_TAS_COMPAT=0',base+'/tests/projectile_impact_test.c',base+'/build/missing-gameplay/impact-kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n",(unsigned char)passed,(unsigned short)failure,(unsigned short)cases'],capture_output=True,text=True,timeout=60)
(out/'impact.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 7296\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,cases=7296,piercing=True,ricochet=True,static_pickups=True,both_heroes=True)
(out/'impact.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
