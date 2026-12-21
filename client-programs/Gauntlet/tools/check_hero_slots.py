"""Player/timer tile preparation against the retained C reference on AVR."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/hero-slots'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text()
start=source.index('.section .text.HeroSlots,');end=source.index('.section ',start+1)
(out/'kernel.S').write_text(source[start:end])
elf=base+'/build/hero-slots/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/hero_slots_test.c',base+'/build/hero-slots/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=60)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=74240,fine_offsets=64,heights=[8,16,24],origins=12,
 background_call_order=True,background_arguments=True,slots_and_guards=True,opacity_masks=True,cache_limit=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
