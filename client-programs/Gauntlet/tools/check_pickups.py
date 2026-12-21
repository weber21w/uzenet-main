"""Compare production AVR pickups with the retained C, including ordered calls."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/saves'
source=(root/'monsters.c').read_text();start=source.index('static void __attribute__((optimize("tree-ter"))) Touch(')
a=source.index('{',start);b=a+1;depth=1
while depth:
 depth+=(source[b]=='{')-(source[b]=='}');b+=1
(root/'tests/reference/pickups.c').write_text(source[start:b].replace('Touch(', 'TouchReference(',1)+'\n')
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
elf=base+'/build/saves/pickups.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-std=gnu99',base+'/tests/pickups_test.c',base+'/pickups.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n", passed, failure, cases'],text=True,capture_output=True,timeout=120)
(out/'pickups.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 16384\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=16384,ordered_calls=True,source='retained C pickup rules')
(out/'pickups.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
