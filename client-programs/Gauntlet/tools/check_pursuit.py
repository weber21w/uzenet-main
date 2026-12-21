from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/missing-gameplay'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/');elf=base+'/build/missing-gameplay/pursuit.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-DGAUNTLET_TAS_COMPAT=0',base+'/tests/pursuit_test.c',base+'/pursuit.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],capture_output=True,text=True,timeout=60)
(out/'pursuit.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 38400\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,cases=38400,wrapping=True,invisibility=True,repellent=True)
(out/'pursuit.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
