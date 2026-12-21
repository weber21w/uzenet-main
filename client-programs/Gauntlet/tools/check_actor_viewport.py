"""Direct target-field reads versus the viewport result of player swaps."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/deadline-optimization'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/');elf=base+'/build/deadline-optimization/viewport.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-I'+base,'-Os','-g','-fno-toplevel-reorder','-DGAUNTLET_TAS_COMPAT=0',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',base+'/tests/actor_viewport_test.c',base+'/frame-helpers.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run',
 '-ex','printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],text=True,capture_output=True,timeout=90)
(out/'viewport.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 65932\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,cases=65932,viewport_cases=65788,shot_reserve_cases=144,all_position_words=True,side_enabled_and_wrap_edges=True,contexts_unchanged=True)
(out/'viewport.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
