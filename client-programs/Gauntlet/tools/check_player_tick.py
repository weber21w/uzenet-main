"""Player orchestration AVR/C equivalence, ordered calls and resulting state."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/join-compression';out.mkdir(exist_ok=True)
source=(root/'monsters.c').read_text();start=source.index('static void __attribute__((optimize("tree-ter"))) PlayerTick(')
a=source.index('{',start);b=a+1;depth=1
while depth:
 depth+=(source[b]=='{')-(source[b]=='}');b+=1
ref=source[start:b].replace('PlayerTick(', 'PlayerTickReference(',1)
(root/'tests/reference/player_tick.c').write_text(ref+'\n')
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
elf=base+'/build/join-compression/player-tick.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-std=gnu99','-Wall','-Wextra','-Werror','-fwrapv',base+'/tests/player_tick_test.c',base+'/player-tick.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],text=True,capture_output=True,timeout=120)
(out/'player-tick.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 32768\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=32768,ordered_calls=True,all_buttons=True,death=True,teleport=True,pickups=True,potions=True,shots=True)
(out/'player-tick.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
