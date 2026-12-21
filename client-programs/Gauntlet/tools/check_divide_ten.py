"""Exhaust the production AVR word divider and its private caller ABI."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/compose-nibbles'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text()
a=source.index('.section .text.DivideByTen,');b=source.index('.size DivideByTen',a)
b=source.index('\n',b)
(out/'divider.S').write_text(source[a:b]+'\n')
elf=base+'/build/compose-nibbles/divider.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 base+'/tests/divide_ten_test.c',base+'/build/compose-nibbles/divider.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=60)
(out/'divider.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 65536\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,values=65536,exact_quotient_and_remainder=True,
            preserves=['r18','r20','Z'],r1_zero=True)
(out/'divider.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
