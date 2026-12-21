"""AVR oracle for treasure-results health awards and player context order."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/results-award-asm'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(out/'before/monsters.c').read_text();a=s.index('u8 PlayerResults(');b=s.index('static void RankUp(',a)
(out/'results-award-reference.inc').write_text(s[a:b].replace('PlayerResults(','PlayerResultsReference(',1))
elf=base+'/build/results-award-asm/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-I'+base+'/build/results-award-asm',
 '-DGAUNTLET_TAS_COMPAT=0','-DGAUNTLET_PASSWORDS=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/results_award_test.c',base+'/results-award.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],text=True,capture_output=True,timeout=180)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 135152\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,cases=135152,all_health_values=True,all_pending_masks=True,all_character_rank_cap_boundaries=True,
       player_counts=[0,1,2],ordered_calls=True,health_wrap=True)
(out/'test.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
