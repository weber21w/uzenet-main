"""Compare the compact loader with its retained C reference in AVR simulation."""
from pathlib import Path
import subprocess,re
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/uzenet-default';out.mkdir(exist_ok=True)
base='/mnt/'+ROOT.drive[0].lower()+str(ROOT)[2:].replace('\\','/')
elf=base+'/build/uzenet-default/hero-loader-test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues','-DGAUNTLET_BL5=1',base+'/tests/hero_loader_test.c',base+'/hero-loader.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],capture_output=True,text=True,timeout=60)
(out/'hero-loader-test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 1250\b',p.stdout),p.stdout+p.stderr
print('PASS: 1,250 hero loader cases, including every hero pair, hashing, and read/header/CRC failures')
