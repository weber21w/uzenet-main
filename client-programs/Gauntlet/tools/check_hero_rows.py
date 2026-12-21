"""Whole AVR sprite loop versus sixteen retained row-compositor calls."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/deadline-optimization'
source=(root/'video-init.S').read_text();parts=[]
for name in ('ComposeHeroRow','ComposeHeroRows','PairEncode','PairEncodeR22'):
    a=source.index('.section .text.'+name+',');b=source.find('.section ',a+1)
    parts.append(source[a:b if b>=0 else len(source)])
(out/'rows.S').write_text(''.join(parts))
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/');elf=base+'/build/deadline-optimization/rows.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/hero_rows_test.c',base+'/tests/reference/pair_composition.S',base+'/build/deadline-optimization/rows.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run',
 '-ex','printf "RESULT %u %u %u\\n",(unsigned char)passed,(unsigned short)failure,(unsigned short)cases'],text=True,capture_output=True,timeout=90)
(out/'rows.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 4096\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,cases=4096,all_fine_xy=True,heights=[0,8,16,24],flash_values=[0,128,133,255],
       clipped_and_exhausted_slots=True,last_world_slot=True,full_cache_guards=True)
(out/'rows.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
