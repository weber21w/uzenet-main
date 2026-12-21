"""Check production actor sweep selection around dead/co-op player states."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
out=root/'build/actor-targeting';out.mkdir(parents=True,exist_ok=True)
source=(root/'monsters.c').read_text()
start=source.index('static void ActorTick(void){')
stop=source.index('\n#if !GAUNTLET_TAS_COMPAT\nasm(',start)
(out/'actor-tick-production.c').write_text(source[start:stop])
def unix(p):return '/mnt/'+p.drive[0].lower()+str(p)[2:].replace('\\','/')
elf=unix(out/'tick.elf')
subprocess.run(['wsl','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-DGAUNTLET_TAS_COMPAT=0','-I'+unix(out),unix(root/'tests/actor_tick_test.c'),'-o',elf],check=True)
p=subprocess.run(['wsl','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %u\\n",(unsigned char)passed,(unsigned short)failure,(unsigned short)cases'],
 capture_output=True,text=True,timeout=30)
(out/'tick.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 512\b',p.stdout),p.stdout+p.stderr
result=dict(passed=True,cases=512,scope='Production ActorTick with scan/viewport/timer stubs; both living, either survivor, neither alive, partial sweeps and potion state')
(out/'tick.json').write_text(json.dumps(result,indent=2)+'\n');print(result)
