"""Production HUD formatter, all words and consumable byte pairs, with guards."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/compose-nibbles'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text()
def section(name):
 a=source.index('.section .text.'+name+',');b=source.index('.size '+name+',',a)
 return source[a:source.index('\n',b)]+'\n'
(out/'hud-numbers.S').write_text(''.join(section(n) for n in ['HudInventoryText','Decimal','DivideByTen']))
elf=base+'/build/compose-nibbles/hud-numbers.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-DGAUNTLET_TAS_COMPAT=0',
 base+'/tests/hud_numbers_test.c',base+'/build/compose-nibbles/hud-numbers.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=90)
(out/'hud-numbers.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 65536\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,cases=65536,all_health_and_treasure_words=True,
 all_consumable_byte_pairs=True,rank_notice=True,scratch_guards=True)
(out/'hud-numbers.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
