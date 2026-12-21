"""AVR ordered-effect equivalence for removal and exhaustive passability."""
from pathlib import Path
import subprocess,re,json
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/remove-asm';out.mkdir(exist_ok=True)
source=(ROOT/'monsters.c').read_text()
for start,stop,replace,path in (
 ('static void __attribute__((noinline,used)) Remove(', '#else\nextern void Remove', 'static void RemoveReference(', 'actor_remove.c'),
 ('u8 __attribute__((noinline)) Walkover(', '#else\nextern u8 Walkover', 'static u8 WalkoverReference(', 'walkover.c')):
 a=source.index(start);b=source.index(stop,a)
 assert source[a:b].replace(start,replace)==(ROOT/'tests/reference'/path).read_text(),path
base='/mnt/'+ROOT.drive[0].lower()+str(ROOT)[2:].replace('\\','/')
elf=base+'/build/remove-asm/check.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues',base+'/tests/actor_retire_test.c',base+'/actor-retire.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],capture_output=True,text=True,timeout=60)
(out/'check.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 73728\b',p.stdout),p.stdout+p.stderr
print('PASS: 8192 ordered removal cases; 65536 passability cases')
