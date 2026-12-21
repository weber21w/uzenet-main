"""Execute monster-art selection against the original C on AVR."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/monster-art'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
elf=base+'/build/monster-art/test.elf'
source=(root/'foreground.S').read_text();start=source.index('.section .text.MonsterArt,')
end=source.index('.section ',start+1);(out/'kernel.S').write_text(source[start:end])
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/monster_art_test.c',base+'/build/monster-art/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=60)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=131072,all_kind_direction_bytes=True,
 all_portal_base_direction_bytes=True,read_address_count=True,art_palette_and_guards=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
