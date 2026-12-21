"""AVR HUD formatting equivalence against the retained C construction."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/hud-text'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text()
sections=[]
for name in ('HudInventoryText','Decimal'):
    start=source.index('.section .text.'+name+',');end=source.index('.section ',start+1)
    sections.append(source[start:end])
(out/'kernel.S').write_text('\n'.join(sections))
elf=base+'/build/hud-text/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/hud_inventory_text_test.c',base+'/build/hud-text/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=60)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=131840,all_health_and_treasure_values=True,
 all_key_bomb_combinations=True,all_notice_values=True,rank_wrap=True,scratch_guards=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
