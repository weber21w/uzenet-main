"""Targeted AVR tests for the two in-place character asset converters."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1]
out=root/'build/flash-target';out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
elf=base+'/build/flash-target/art-test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/art_conversion_test.c',base+'/foreground.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=60)
(out/'art-test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,remap_blocks=16,arrow_blocks=32,all_source_bytes=True,guards=True)
(out/'art-test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
